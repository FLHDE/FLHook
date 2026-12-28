#include "SolarControl.hpp"

namespace Plugins::SolarControl
{
	/**
	 * @brief Creates a solar. The game also calls this instead of pub::SpaceObj::CreateSolar, see HookMissionSolarCreation.
	 * @param spaceId Receives the ID of the solar.
	 * @param solarInfo The description of the solar.
	 * @return 0 if it has worked.
	 */
	static int __cdecl CreateSolar(uint& spaceId, pub::SpaceObj::SolarInfo& solarInfo)
	{
		spaceId = Hk::Solar::Create(solarInfo);
		return spaceId ? 0 : -1;
	}

	void HookMissionSolarCreation()
	{
		static PatchList patches;
		static bool isDone = false;
		if (!std::exchange(isDone, true))
			patches.ReplacePointer(CONTENT_ADDR(0x1134D4), CreateSolar);
	}

	bool CheckSolar(const std::wstring& name)
	{
		const auto found = global->config.solars.find(name);
		if (found == global->config.solars.end())
		{
			Console::ConErr(std::format("There is no solar with the name '{}' in the settings.", ToNarrow(name)));
			return false;
		}

		const auto& solar = found->second;
		bool isValid = true;
		const auto check = [&isValid, &name](bool isKnown, const char* what, const std::string& nickname) {
			if (isKnown)
				return;
			Console::ConErr(std::format("The {} '{}' of the solar '{}' does not exist, so it can't be created.", what, nickname, ToNarrow(name)));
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

	/**
	 * @brief Creates the name and the faction of a solar.
	 * @param archetype The solar from the settings.
	 * @return The ID of the reputation.
	 */
	static int CreateReputation(const Solar& archetype)
	{
		FmtStr name(archetype.nameId, nullptr);
		name.begin_mad_lib(archetype.nameId);
		name.end_mad_lib();

		int reputation = 0;
		pub::Reputation::Alloc(reputation, name, name);
		if (!archetype.faction.empty())
		{
			uint faction = 0;
			pub::Reputation::GetReputationGroup(faction, archetype.faction.c_str());
			pub::Reputation::SetAffiliation(reputation, faction);
		}
		return reputation;
	}

	uint CreateUserDefinedSolar(const std::wstring& name, Vector position, const Matrix& rotation, SystemId system, bool varyPosition, bool mission)
	{
		if (!CheckSolar(name))
			return 0;

		Console::ConDebug(std::format("Spawning solar '{}'", ToNarrow(name)));
		const Solar& archetype = global->config.solars[name];

		pub::SpaceObj::SolarInfo solarInfo {};
		solarInfo.iFlag = 4;

		solarInfo.iArchId = CreateID(archetype.archetype.c_str());
		if (!archetype.loadout.empty())
			solarInfo.iLoadoutId = CreateID(archetype.loadout.c_str());
		solarInfo.iHitPointsLeft = 1000;
		solarInfo.systemId = system;
		solarInfo.mOrientation = rotation;
		solarInfo.Costume.head = CreateID("benchmark_male_head");
		solarInfo.Costume.body = CreateID("benchmark_male_body");
		solarInfo.iVoiceId = CreateID("atc_leg_m01");
		// No other solar may ever have had this name, because destroyed ones still exist
		const auto number = std::to_string(++global->createdSolars);
		strcpy_s(solarInfo.cNickName, (ToNarrow(name).substr(0, sizeof(solarInfo.cNickName) - 1 - number.size()) + number).c_str());

		solarInfo.vPos = varyPosition ? Hk::Math::RandomPlaceNear(position) : position;

		if (!archetype.base.empty())
			solarInfo.baseId = CreateID(archetype.base.c_str());

		if (mission)
			solarInfo.mission = 1;

		solarInfo.iRep = CreateReputation(archetype);

		const uint spaceId = Hk::Solar::Create(solarInfo);

		if (!archetype.pilot.empty())
			Hk::Personalities::SetPilot(spaceId, archetype.pilot, "NOTHING");

		pub::SpaceObj::SetRelativeHealth(spaceId, 1);

		global->spawnedSolars[spaceId] = solarInfo;

		return spaceId;
	}

	std::vector<uint> CreateUserDefinedSolarFormation(const std::wstring& formation, const Vector& position, uint system)
	{
		const auto parts = global->config.formations.find(formation);
		if (parts == global->config.formations.end())
		{
			Console::ConErr(std::format("There is no formation with the name '{}' in the settings.", ToNarrow(formation)));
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
