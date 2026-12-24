/**
 * @date August, 2023
 * @author Raikkonen
 * @defgroup SolarControl Solar Control
 * @brief
 * The Solar Control plugin allows Solar Objects to be spawned.
 * It also contains fixes for Nomad Airlocks not being dockable, and mission solars missing a loadout
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - solarcreate <number> <name> - Creates X amount of the specified Solars. The name for the Solar is configured in the json file.
 * - solarformationcreate <name> - Creates a specified premade formation of solars. The name for the formation is configured in the json file.
 * - solardestroy - Destroys all spawned solars.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * SolarCommunicator: exposes CreateUserDefinedSolar method with parameters (const std::wstring& name, Vector position, const Matrix& rotation, SystemId
 * systemId, bool varyPosition, bool mission) and CreateUserDefinedSolarFormation method with parameters (SolarArchFormation& formation, const Vector& position,
 * uint system)
 */

#include "SolarControl.h"

#include <ranges>

namespace Plugins::SolarControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup SolarControl
	 * @brief Sends a custom Solar Packet for the spaceId using the solarInfo struct. A modified packet is needed because vanilla misses the loadout
	 */
	void SendSolarPacket(uint& spaceId, pub::SpaceObj::SolarInfo& solarInfo)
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
	int __cdecl CreateSolar(uint& spaceId, pub::SpaceObj::SolarInfo& solarInfo)
	{
		// Hack server.dll so it does not call create solar packet send
		char* serverHackAddress = reinterpret_cast<char*>(hModServer) + 0x2A62A;
		constexpr char serverHack[] = {'\xEB'};
		WriteProcMem(serverHackAddress, &serverHack, 1);

		// Create the Solar
		const int result = pub::SpaceObj::CreateSolar(spaceId, solarInfo);

		// Send solar creation packet
		SendSolarPacket(spaceId, solarInfo);

		// Undo the server.dll hack
		constexpr char serverUnHack[] = {'\x74'};
		WriteProcMem(serverHackAddress, &serverUnHack, 1);

		return result;
	}

	/** @ingroup SolarControl
	 * @brief Hooks solar creation in content.dll to fix fl-bug in MP where loadout is not sent. content.dll is not loaded yet when LoadSettings runs at
	 * startup, so this has to be called later
	 */
	void HookMissionSolarCreation()
	{
		const HMODULE content = GetModuleHandle("content.dll");
		if (!content)
		{
			Console::ConWarn("content.dll is not loaded. Mission solars will be sent to clients without their loadout");
			return;
		}

		std::byte* addressCreateSolar = (reinterpret_cast<std::byte*>(content) + 0x1134D4);
		auto const createSolar = reinterpret_cast<FARPROC>(CreateSolar);
		WriteProcMem(addressCreateSolar, &createSolar, 4);
	}

	/** @ingroup SolarControl
	 * @brief Returns a loaded personality
	 */
	pub::AI::SetPersonalityParams GetPersonality(const std::string& personalityString)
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
			si.vPos.x = position.x + Hk::Math::RandomFloat(0, 1000);
			si.vPos.y = position.y + Hk::Math::RandomFloat(0, 1000);
			si.vPos.z = position.z + Hk::Math::RandomFloat(0, 2000);
		}
		else
		{
			si.vPos.x = position.x;
			si.vPos.y = position.y;
			si.vPos.z = position.z;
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

	/** @ingroup SolarControl
	 * @brief Admin command to create a user defined solar
	 */
	void AdminCommandSolarCreate(CCmds* commands, uint amount, const std::wstring& solarType)
	{
		if (amount == 0)
		{
			amount = 1;
		}

		if (!global->config->solars.contains(solarType))
		{
			commands->Print("ERR Wrong Solar name\n");
			return;
		}

		const auto ship = Hk::Player::GetShip(commands->GetAdminName());
		if (ship.has_error())
		{
			commands->PrintError(ship.error());
			return;
		}

		const uint system = Hk::Player::GetSystem(commands->GetAdminName()).value();

		Vector pos {};
		Matrix rot {};
		pub::SpaceObj::GetLocation(ship.value(), pos, rot);

		for (uint i = 0; i < amount; i++)
		{
			CreateUserDefinedSolar(solarType, pos, rot, system, true, false);
		}
	}

	void AdminCommandSolarFormationCreate(CCmds* commands, const std::wstring& formationName)
	{
		if (!global->config->formations.contains(formationName))
		{
			commands->Print("ERR Wrong Solar formation name\n");
			return;
		}

		const auto ship = Hk::Player::GetShip(commands->GetAdminName());
		if (ship.has_error())
		{
			commands->PrintError(ship.error());
			return;
		}

		const uint system = Hk::Player::GetSystem(commands->GetAdminName()).value();

		Vector pos {};
		Matrix rot {};
		pub::SpaceObj::GetLocation(ship.value(), pos, rot);

		CreateUserDefinedSolarFormation(formationName, pos, system);
	}

	/** @ingroup SolarControl
	 * @brief Admin command to delete all spawned solars
	 */
	void AdminCommandSolarKill(CCmds* commands)
	{
		for (auto const& [id, name] : global->spawnedSolars)
		{
			pub::SpaceObj::SetRelativeHealth(id, 0.0f);
		}

		global->spawnedSolars.clear();
		commands->Print("OK\n");
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"solarcreate", L"<count> <solar name>", AdminCommandSolarCreate, L"Creates solars next to you.")),
	    OnlyInGame(AdminCommand(
	        RIGHT_SUPERADMIN, L"solarformationcreate", L"<formation name>", AdminCommandSolarFormationCreate, L"Creates a formation of solars next to you.")),
	    WithConfirmation(AdminCommand(RIGHT_SUPERADMIN, L"solardestroy", L"", AdminCommandSolarKill, L"Destroys all solars that were created.")),
	};

	/** @ingroup SolarControl
	 * @brief Load settings hook
	 */
	void LoadSettings()
	{
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());
		global->spawnedSolars.clear();

		try
		{
			global->log = spdlog::basic_logger_mt<spdlog::async_factory>("solars", "logs/solar.log");
		}
		catch (const std::exception& ex)
		{
			// An unwritable logs directory must not stop the plugin from loading.
			global->log = nullptr;
			Console::ConWarn(std::format("Solar Control: unable to open logs/solar.log for writing ({}).", ex.what()));
		}

		global->baseRedirects.clear();
		for (const auto& [from, to] : global->config->baseRedirects)
			global->baseRedirects[CreateID(from.c_str())] = CreateID(to.c_str());
	}

	/** @ingroup SolarControl
	 * @brief We have to spawn and hook content.dll here since the Startup/LoadSettings hooks are too early
	 */
	void Login([[maybe_unused]] struct SLoginInfo const& loginInfo, [[maybe_unused]] const uint& client)
	{
		if (global->firstRun)
		{
			// Cleared before anything is spawned. If spawning one solar throws, the next login must not spawn the ones before it a second time
			global->firstRun = false;

			HookMissionSolarCreation();

			for (const auto& name : global->config->solars | std::views::keys)
				CheckSolar(name);

			for (const auto& solar : global->config->startupSolars)
			{
				if (Hk::Math::RandomFloat(0, 100) < solar.chance)
					CreateUserDefinedSolar(solar.solar, solar.position, EulerMatrix(solar.rotation), CreateID(solar.system.c_str()), false, false);
			}
		}
	}

	/** @ingroup SolarControl
	 * @brief Set target hook. Used to send a docking request if an airlock is selected since vanilla doesn't make this dockable by default. The player has to
	 * be within the configured airlockDockRange of it. From further away they are told why nothing happens
	 */
	void SetTarget(const ClientId& client, struct XSetTarget const& target)
	{
		uint type = 0;
		pub::SpaceObj::GetType(target.iSpaceId, type);

		if (!(type & OBJ_AIRLOCK_GATE) || std::ranges::find(global->pendingDockingRequests, client) != global->pendingDockingRequests.end())
		{
			return;
		}

		const auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
		{
			return;
		}

		// Listed until the timer clears it, so that neither the request nor the message is repeated if the client sends its target again
		global->pendingDockingRequests.emplace_back(client);

		Vector shipPosition {};
		Vector airlockPosition {};
		Matrix unused {};
		pub::SpaceObj::GetLocation(ship.value(), shipPosition, unused);
		pub::SpaceObj::GetLocation(target.iSpaceId, airlockPosition, unused);

		if (Hk::Math::Distance3D(shipPosition, airlockPosition) > global->config->airlockDockRange)
		{
			PrintUserCmdText(client, L"Dock denied. Destination is too far.");
			return;
		}

		pub::SpaceObj::DockRequest(ship.value(), target.iSpaceId);
	}

	/** @ingroup SolarControl
	 * @brief Timer to set the relative health of spawned solars. This fixes the glitch where spawned solars are not dockable
	 */
	void RelativeHealthTimer()
	{
		for (const auto& name : global->spawnedSolars | std::views::keys)
		{
			if (Universe::get_base(global->spawnedSolars[name].baseId))
			{
				pub::SpaceObj::SetRelativeHealth(name, 1.0f);
			}
		}
	}

	/** @ingroup SolarControl
	 * @brief Timer to clear the docking requests vector. This vector exists to stop the server from spamming docking requests when using SetTarget
	 */
	void ClearDockingRequestsTimer()
	{
		global->pendingDockingRequests.clear();
	}

	// Timers
	const std::vector<Timer> timers = {{RelativeHealthTimer, 5}, {ClearDockingRequestsTimer, 5}};

	void PlayerLaunch([[maybe_unused]] ShipId& shipId, ClientId& client)
	{
		// Only players who docked at a base with a redirect have an entry, see BaseEnter
		const auto redirect = global->pendingRedirects.find(client);
		if (redirect == global->pendingRedirects.end())
		{
			return;
		}

		const uint redirectBase = redirect->second;
		if (const auto beamResult = Hk::Player::Beam(client, redirectBase); beamResult.has_error())
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Error when beaming player: {}", wstos(Hk::Err::ErrGetText(beamResult.error()))));

			// The player was not moved, so there will be no arrival to clear the entry
			global->pendingRedirects.erase(client);
		}
		else
		{
			PrintUserCmdText(client, L"Redirecting undock. Please launch again.");
		}
	}

	//! Base Enter hook
	void BaseEnter(const uint& baseId, ClientId& client)
	{
		// An entry at this point means the player has just been beamed here by a redirect. Clear it, so that their next launch from this base is a normal one
		if (global->pendingRedirects.erase(client))
		{
			return;
		}

		// Bases without a redirect get no entry. Looking the base up with operator[] would add it to the map with a target of 0, and the launch would then
		// try to beam the player to that
		if (const auto redirect = global->baseRedirects.find(baseId); redirect != global->baseRedirects.end())
		{
			global->pendingRedirects[client] = redirect->second;
		}
	}

	void ClearClientInfo(ClientId& client)
	{
		global->pendingRedirects.erase(client);
	}

	// IPC
	SolarCommunicator::SolarCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->CreateSolar = CreateUserDefinedSolar;
		this->CreateSolarFormation = CreateUserDefinedSolarFormation;
	}
} // namespace Plugins::SolarControl

using namespace Plugins::SolarControl;

DefaultDllMainSettings(LoadSettings);

REFL_AUTO(type(Solar), field(archetype, AttrPick(GameList::SolarArchetypes), AttrHelp("What it looks like.")),
    field(loadout, AttrPick(GameList::Loadouts), AttrHelp("What is mounted on it, for example lights and weapons. This can be empty.")),
    field(faction, AttrPick(GameList::Factions), AttrHelp("Who it belongs to. This can be empty.")),
    field(nameId, AttrPick(GameList::Texts), AttrHelp("Its name. The button searches in all texts of the game.")),
    field(base, AttrPick(GameList::Bases), AttrHelp("The base that players get to if they dock at it. This can be empty.")),
    field(pilot, AttrPick(GameList::Pilots), AttrHelp("How well it fights, if it has weapons. This can be empty.")));
REFL_AUTO(type(StartupSolar), field(solar, AttrPickFrom("solars"), AttrHelp("One of the solars from the settings.")),
    field(system, AttrPick(GameList::Systems), AttrHelp("The system where it appears.")),
    field(position, AttrHelp("Where it appears in the system, in metres from the middle. y is the height.")),
    field(rotation, AttrHelp("How it is turned around x, y and z, in degrees.")),
    field(chance, AttrMin {0.0f}, AttrMax {100.0f}, AttrHelp("How likely it is to appear, in percent. With 0 it never does, and with 100 always.")));
REFL_AUTO(type(FormationPart), field(solar, AttrPickFrom("solars"), AttrHelp("One of the solars from the settings.")),
    field(position, AttrHelp("Where it is compared to the middle of the formation, in metres. y is the height.")),
    field(rotation, AttrHelp("How it is turned around x, y and z, in degrees.")));
REFL_AUTO(type(Config), field(solars, AttrColumns("Solar"), AttrHelp("The solars that admins can create with .solarcreate, and that other plugins use.")),
    field(startupSolars, AttrHelp("The solars that appear when the first player logs in after the start of the server.")),
    field(formations, AttrColumns("Formation", "Solars"), AttrHelp("Groups of solars that admins can create with .solarformationcreate.")),
    field(baseRedirects, AttrPick(GameList::Bases, GameList::Bases), AttrColumns("From", "To"),
        AttrHelp("Players who have docked at the first base get to the second one when they leave.")),
    field(airlockDockRange, AttrHelp("How close players must be to an airlock to dock at it, in metres.")));

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pluginInfo)
{
	pluginInfo->name(SolarCommunicator::pluginName);
	pluginInfo->shortName("solar_control");
	pluginInfo->mayUnload(true);
	pluginInfo->settings<Config>();
	pluginInfo->returnCode(&global->returnCode);
	pluginInfo->timers(&timers);
	pluginInfo->adminCommands(&adminCommands);
	pluginInfo->versionMajor(PluginMajorVersion::VERSION_04);
	pluginInfo->versionMinor(PluginMinorVersion::VERSION_00);

	using enum HookStep;
	pluginInfo->emplaceHook(HookedCall::IServerImpl__Login, &Login);
	pluginInfo->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, After);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__SetTarget, &SetTarget, After);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pluginInfo->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch, After);
	pluginInfo->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, After);

	// Register IPC
	global->communicator = new SolarCommunicator(SolarCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator);
}
