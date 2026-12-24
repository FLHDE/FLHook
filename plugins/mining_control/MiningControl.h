#pragma once
#include <FLHook.hpp>

namespace Plugins::MiningControl
{
	//! More ore for some players
	struct PlayerBonus : Reflectable
	{
		std::string loot = "commodity_gold";
		float multiplier = 0.5f;
		std::string faction = "li_n_grp";
		std::vector<std::string> ships = {"ge_fighter"};
		std::vector<std::string> equipment = {"ge_s_scanner_01"};
		std::vector<std::string> guns = {"li_gun01_mark01"};

		// These are not in the file
		uint lootId = 0;
		uint factionId = UINT_MAX;
		std::vector<uint> shipIds;
		std::vector<uint> equipmentIds;
		std::vector<uint> ammoIds;
	};

	//! More ore in some zones
	struct ZoneBonus : Reflectable
	{
		std::string zone = "Zone_Li01_Pittsburgh_debris_001";
		float multiplier = 0.25f;
		std::string replacementLoot;
		float maximumReserve = 100000;
		float rechargeRate = 50;

		// These are not in the file
		uint replacementLootId = 0;
		float currentReserve = 100000;
		float mined = 0;
	};

	//! A struct to represent each client
	struct ClientData
	{
		ClientData() = default;

		bool Setup = false;

		//! The bonuses that the player can get with their reputation, ship and equipment
		std::vector<PlayerBonus> Bonuses;
		int Debug = 0;

		//! The number of hits that still give something, because the player has destroyed rocks that can be mined
		int PendingMineAsteroidEvents = 0;
		int MineAsteroidEvents = 0;
		time_t MineAsteroidSampleStart = 0;
	};

	//! A struct to hold the current status of a zone so their progress persists across restarts
	struct ZoneStats : Reflectable
	{
		std::string Zone;
		float CurrentReserve = 0.0f;
		float Mined = 0.0f;
	};

	//! A struct to load in the stats config file across restarts
	struct MiningStats : Reflectable
	{
		std::string File() override
		{
			char path[MAX_PATH];
			GetUserDataPath(path);
			return std::string(path) + "\\MiningStats.json";
		}

		std::vector<ZoneStats> Stats;
	};

	//! Config data for this plugin
	struct Config : Reflectable
	{
		//! The json file we load out of
		std::string File() override { return "config/mining_control.json"; }

		float multiplier = 1.0f;
		std::vector<PlayerBonus> playerBonuses = {PlayerBonus()};
		std::vector<ZoneBonus> zoneBonuses = {ZoneBonus()};
		int debugLevel = 0;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, ClientData> Clients;
		std::vector<PlayerBonus> playerBonuses;
		std::map<uint, ZoneBonus> zones;
		std::unique_ptr<Config> config = nullptr;
	};
	extern const std::unique_ptr<Global> global;

	// Bonuses.cpp
	void ShowArchetypeWarnings(bool show);
	bool ReadPlayerBonus(PlayerBonus& bonus);
	bool ReadZoneBonus(ZoneBonus& bonus);

	// Mining.cpp
	void SPMunitionCollision(struct SSPMunitionCollisionInfo const& ci, ClientId& client);
	void MineAsteroid(SystemId& clientSystemId, const class Vector& vPos, const uint& crateId, const uint& lootId, const uint& count, ClientId& client);
} // namespace Plugins::MiningControl
