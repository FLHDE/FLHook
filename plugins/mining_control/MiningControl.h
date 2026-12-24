#pragma once
#include <FLHook.hpp>

namespace Plugins::MiningControl
{
	//! A struct that defines a mining bonus to a player if they meet certain criteria
	struct PlayerBonus : Reflectable
	{
		PlayerBonus() = default;
		std::string Loot = "commodity_gold";
		uint LootId = 0;
		float Bonus = 0.0f;
		std::string Rep = "li_n_grp";
		uint RepId = UINT_MAX;
		std::vector<std::string> Ships = {"ge_fighter"};
		std::vector<uint> ShipIds;
		std::vector<std::string> Items = {"ge_s_battery_01"};
		std::vector<uint> ItemIds;
		std::vector<std::string> Ammo = {"missile01_mark01"};
		std::vector<uint> AmmoIds;
	};

	//! A struct that defines a mining bonus for a certain zone in space
	struct ZoneBonus : Reflectable
	{
		ZoneBonus() = default;

		std::string Zone = "ExampleZone";
		float Bonus = 0.0f;
		std::string ReplacementLoot = "commodity_gold";
		uint ReplacementLootId = 0;
		float RechargeRate = 50;
		float CurrentReserve = 100000;
		float MaxReserve = 100000;
		float Mined = 0;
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

		PlayerBonus playerBonusExample;
		ZoneBonus zoneBonusExample;

		std::vector<PlayerBonus> PlayerBonus = {playerBonusExample};
		std::vector<ZoneBonus> ZoneBonus = {zoneBonusExample};
		float GenericFactor = 1.0f;
		int PluginDebug = 0;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, ClientData> Clients;
		std::vector<PlayerBonus> PlayerBonus;
		std::map<uint, ZoneBonus> ZoneBonus;
		std::unique_ptr<Config> config = nullptr;
	};
} // namespace Plugins::MiningControl
