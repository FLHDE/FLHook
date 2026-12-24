#include "SolarControl.h"

namespace Plugins::SolarControl
{
	/** @ingroup SolarControl
	 * @brief Sends a custom Solar Packet for the spaceId using the solarInfo struct. A modified packet is needed because vanilla misses the loadout
	 */
	static void SendSolarPacket(uint& spaceId, pub::SpaceObj::SolarInfo& solarInfo)
	{
		uint unknown = 0;
		if (IObjInspectImpl* inspect = nullptr; GetShipInspect(spaceId, inspect, unknown))
		{
			auto const* solar = reinterpret_cast<CSolar const*>(inspect->cobject());

			solar->launch_pos(solarInfo.vPos, solarInfo.mOrientation, 1);

			struct SolarStruct
			{
				std::byte unknown[0x100];
			};

			SolarStruct solarPacket {};

			const std::byte* address1 = reinterpret_cast<std::byte*>(hModServer) + 0x163F0;
			const std::byte* address2 = reinterpret_cast<std::byte*>(hModServer) + 0x27950;

			// fill struct
			// clang-format off
			__asm
			{
				lea ecx, solarPacket
				mov eax, address1
				call eax
				push solar
				lea ecx, solarPacket
				push ecx
				mov eax, address2
				call eax
				add esp, 8
			}
			// clang-format on
			// Send packet to every client in the system
			PlayerData* playerData = nullptr;
			while ((playerData = Players.traverse_active(playerData)))
			{
				if (playerData->systemId == solarInfo.systemId)
				{
					GetClientInterface()->Send_FLPACKET_SERVER_CREATESOLAR(playerData->iOnlineId, reinterpret_cast<FLPACKET_CREATESOLAR&>(solarPacket));
				}
			}
		}
	}

	/** @ingroup SolarControl
	 * @brief Creates a solar from a solarInfo struct. This also stands in for pub::SpaceObj::CreateSolar in content.dll (see HookMissionSolarCreation), so it
	 * must keep that function's calling convention and return its result: content.dll treats anything but 0 as a failure and then skips giving the mission
	 * solar its pilot
	 */
	static int __cdecl CreateSolar(uint& spaceId, pub::SpaceObj::SolarInfo& solarInfo)
	{
		// Meanwhile, the server does not send the solar to the players. It would do so without the loadout.
		PatchList doNotSend;
		doNotSend.Write(SRV_ADDR(0x2A62A), {0xEB});

		const int result = pub::SpaceObj::CreateSolar(spaceId, solarInfo);
		SendSolarPacket(spaceId, solarInfo);
		return result;
	}

	/** @ingroup SolarControl
	 * @brief Hooks solar creation in content.dll to fix fl-bug in MP where loadout is not sent. content.dll is not loaded yet when LoadSettings runs at
	 * startup, so this has to be called later
	 */
	void HookMissionSolarCreation()
	{
		static PatchList patches;
		patches.ReplacePointer(CONTENT_ADDR(0x1134D4), CreateSolar);
	}

	/** @ingroup SolarControl
	 * @brief Returns a loaded personality
	 */
	static pub::AI::SetPersonalityParams GetPersonality(const std::string& personalityString)
	{
		pub::AI::SetPersonalityParams p;
		p.iStateGraph = pub::StateGraph::get_state_graph("NOTHING", pub::StateGraph::TYPE_STANDARD);
		p.bStateId = true;

		if (const auto personality = Hk::Personalities::GetPersonality(personalityString); personality.has_error())
		{
			AddLog(LogType::Normal, LogLevel::Critical, std::format("{} is not recognised as a pilot name.", personalityString));
		}
		else
		{
			p.personality = personality.value();
		}

		return p;
	}

	/** @ingroup SolarControl
	 * @brief Checks to ensure a solar is valid before attempting to spawn it, because the game would crash otherwise. Everything but the archetype is optional.
	 */
	bool CheckSolar(const std::wstring& name)
	{
		const auto found = global->config->solars.find(name);
		if (found == global->config->solars.end())
		{
			Console::ConErr(std::format("There is no solar with the name '{}' in the settings.", wstos(name)));
			return false;
		}

		const auto& solar = found->second;
		bool isValid = true;
		const auto check = [&isValid, &name](bool isKnown, const char* what, const std::string& nickname) {
			if (isKnown)
				return;
			Console::ConErr(std::format("The {} '{}' of the solar '{}' does not exist, so it can't be created.", what, nickname, wstos(name)));
			isValid = false;
		};

		EquipDescVector loadout;
		pub::GetLoadout(loadout, CreateID(solar.loadout.c_str()));
		uint faction = 0;
		pub::Reputation::GetReputationGroup(faction, solar.faction.c_str());

		check(Archetype::GetSolar(CreateID(solar.archetype.c_str())), "archetype", solar.archetype);
		check(solar.loadout.empty() || !loadout.equip.empty(), "loadout", solar.loadout);
		check(solar.faction.empty() || faction != UINT_MAX, "faction", solar.faction);
		check(solar.base.empty() || Universe::get_base(CreateID(solar.base.c_str())), "base", solar.base);
		check(solar.pilot.empty() || Hk::Personalities::GetPersonality(solar.pilot).has_value(), "pilot", solar.pilot);
		return isValid;
	}

	/** @ingroup SolarControl
	 * @brief Creates a solar defined in the solar json file
	 */
	uint CreateUserDefinedSolar(const std::wstring& name, Vector position, const Matrix& rotation, SystemId system, bool varyPosition, bool mission)
	{
		if (!CheckSolar(name))
			return 0;

		Console::ConDebug(std::format("Spawning solar '{}'", wstos(name)));
		const Solar& arch = global->config->solars[name];

		pub::SpaceObj::SolarInfo si {};
		memset(&si, 0, sizeof(si));
		si.iFlag = 4;

		// Prepare the settings for the space object
		si.iArchId = CreateID(arch.archetype.c_str());
		if (!arch.loadout.empty())
		{
			si.iLoadoutId = CreateID(arch.loadout.c_str());
		}
		si.iHitPointsLeft = 1000;
		si.systemId = system;
		si.mOrientation = rotation;
		si.Costume.head = CreateID("benchmark_male_head");
		si.Costume.body = CreateID("benchmark_male_body");
		si.Costume.lefthand = 0;
		si.Costume.righthand = 0;
		si.Costume.accessories = 0;
		si.iVoiceId = CreateID("atc_leg_m01");
		std::string npcId = wstos(name) + std::to_string(global->spawnedSolars.size());
		strncpy_s(si.cNickName, sizeof(si.cNickName), npcId.c_str(), name.size() + global->spawnedSolars.size());

		// Do we need to vary the starting position slightly? Useful when spawning multiple objects
		si.vPos = position;
		if (varyPosition)
		{
			si.vPos.x += Hk::Math::RandomFloat(0, 1000);
			si.vPos.y += Hk::Math::RandomFloat(0, 1000);
			si.vPos.z += Hk::Math::RandomFloat(0, 2000);
		}

		// Which base this links to
		if (!arch.base.empty())
			si.baseId = CreateID(arch.base.c_str());

		// Mission base?
		if (mission)
		{
			si.mission = 1;
		}

		// Define the string used for the scanner name.ad.
		FmtStr scannerName(arch.nameId, nullptr);
		scannerName.begin_mad_lib(arch.nameId);
		scannerName.end_mad_lib();

		// Define the string used for the solar name.
		FmtStr solarName(arch.nameId, nullptr);
		solarName.begin_mad_lib(arch.nameId);
		solarName.end_mad_lib();

		// Set Reputation
		pub::Reputation::Alloc(si.iRep, scannerName, solarName);

		if (!arch.faction.empty())
		{
			uint faction = 0;
			pub::Reputation::GetReputationGroup(faction, arch.faction.c_str());
			pub::Reputation::SetAffiliation(si.iRep, faction);
		}

		// Make sure the system is loaded. FLHook loads every system that has a base when the server starts; a system with no base stays unloaded until a
		// ship enters it, and until then it has no physics. A solar created there gets no collision body, and one whose model has several parts throws in
		// server.dll while it is being created. This does nothing when the system is already loaded
		pub::System::LoadSystem(si.systemId);

		// Spawn the solar object
		uint spaceId = 0;
		CreateSolar(spaceId, si);

		if (!arch.pilot.empty())
		{
			pub::AI::SetPersonalityParams personalityParams = GetPersonality(arch.pilot);
			pub::AI::SubmitState(spaceId, &personalityParams);
		}

		// Set the visible health for the Space Object
		pub::SpaceObj::SetRelativeHealth(spaceId, 1);

		global->spawnedSolars[spaceId] = si;

		return spaceId;
	}

	/** @ingroup SolarControl
	 * @brief Creates a premade group of solars defined in the solar json file
	 */
	std::vector<uint> CreateUserDefinedSolarFormation(const std::wstring& formation, const Vector& position, uint system)
	{
		const auto parts = global->config->formations.find(formation);
		if (parts == global->config->formations.end())
		{
			Console::ConErr(std::format("There is no formation with the name '{}' in the settings.", wstos(formation)));
			return {};
		}

		std::vector<uint> spaceIds;
		for (const auto& part : parts->second)
		{
			const Vector place = {position.x + part.position.x, position.y + part.position.y, position.z + part.position.z};
			spaceIds.push_back(CreateUserDefinedSolar(part.solar, place, EulerMatrix(part.rotation), system, false, false));
		}
		return spaceIds;
	}
} // namespace Plugins::SolarControl
