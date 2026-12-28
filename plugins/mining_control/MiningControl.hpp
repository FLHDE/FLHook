#pragma once
#include <FLHook.hpp>

namespace Plugins::MiningControl
{
	/** @brief More ore for some players. */
	struct PlayerBonus : Reflectable
	{
		std::string loot = "commodity_gold";
		SETTING(loot, "The ore that this bonus is for.", Pick(GameList::Goods));

		float multiplier = 0.5f;
		SETTING(multiplier, "What the amount of ore is multiplied by. Players without a bonus have 0.5.");

		std::string faction = "li_n_grp";
		SETTING(faction, "Only players of this faction get the bonus. If this is empty, everyone can get it.", Pick(GameList::Factions));

		std::vector<std::string> ships = {"ge_fighter"};
		SETTING(ships, "Only these ships get the bonus. If this is empty, all do.", Pick(GameList::Ships));

		std::vector<std::string> equipment = {"ge_s_scanner_01"};
		SETTING(equipment, "The ship must have all of these mounted. This can be empty.", Pick(GameList::Equipment));

		std::vector<std::string> guns = {"li_gun01_mark01"};
		SETTING(guns, "The bonus is only for ore that is mined with one of these guns.", Pick(GameList::Equipment));

		// These are not in the file
		uint lootId = 0;
		uint factionId = UINT_MAX;
		std::vector<uint> shipIds;
		std::vector<uint> equipmentIds;
		std::vector<uint> ammoIds;
	};

	/** @brief More ore in some zones. */
	struct ZoneBonus : Reflectable
	{
		std::string zone = "Zone_Li01_Pittsburgh_debris_001";
		SETTING(zone, "The asteroid field. The command .printminezones shows what each has.", Pick(GameList::AsteroidFields));

		float multiplier = 0.25f;
		SETTING(multiplier, "What the amount of ore is multiplied by. Zones that are not in the list have 0.25.");

		std::string replacementLoot;
		SETTING(replacementLoot, "Players get this instead of what the zone usually has. This can be empty.", Pick(GameList::Goods));

		float maximumReserve = 100000;
		SETTING(maximumReserve, "The most ore that can be in the zone. The less is left, the less players get.");

		float rechargeRate = 50;
		SETTING(rechargeRate, "How much ore is added to the zone each minute.");

		// These are not in the file
		uint replacementLootId = 0;
		float currentReserve = 100000;
		float mined = 0;
	};

	/** @brief What is known about a player. */
	struct ClientData
	{
		ClientData() = default;

		bool isSetUp = false;

		// The bonuses that the player can get with their reputation, ship and equipment
		std::vector<PlayerBonus> bonuses;
		int debug = 0;

		// The number of hits that still give something, because the player has destroyed rocks that can be mined
		int pendingMineAsteroidEvents = 0;
		int mineAsteroidEvents = 0;
		time_t mineAsteroidSampleStart = 0;
	};

	/** @brief How much is left in a zone. */
	struct ZoneStats : Reflectable
	{
		std::string Zone;
		SETTING(Zone);
		float CurrentReserve = 0.0f;
		SETTING(CurrentReserve);
		float Mined = 0.0f;
		SETTING(Mined);
	};

	/** @brief How much is left in all zones, as it is in the file. */
	struct MiningStats : Reflectable
	{
		std::string File() override
		{
			char path[MAX_PATH];
			GetUserDataPath(path);
			return std::string(path) + "\\MiningStats.json";
		}

		std::vector<ZoneStats> Stats;
		SETTING(Stats);
	};

	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/mining_control.json"; }

		float multiplier = 1.0f;
		SETTING(multiplier, "The amount of ore is multiplied by this everywhere.");

		std::vector<PlayerBonus> playerBonuses = {PlayerBonus()};
		SETTING(playerBonuses, "How much some factions, ships or guns get.");

		std::vector<ZoneBonus> zoneBonuses = {ZoneBonus()};
		SETTING(zoneBonuses, "How much there is in some zones.");

		int debugLevel = 0;
		SETTING(debugLevel, "Shows admins how the amount of ore is worked out. 0 switches it off, and 2 shows more than 1.", Min(0), Max(2));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, ClientData> clients;
		std::vector<PlayerBonus> playerBonuses;
		std::map<uint, ZoneBonus> zones;
		Config config;
	};
	extern const std::unique_ptr<Global> global;

	// Bonuses.cpp

	/**
	 * @brief Finds the IDs for the names in a bonus for players.
	 * @param bonus The bonus.
	 * @return False if it can't be used.
	 */
	bool ReadPlayerBonus(PlayerBonus& bonus);

	/**
	 * @brief Checks a bonus for a zone, and replaces values that make no sense.
	 * @param bonus The bonus.
	 * @return False if it can't be used.
	 */
	bool ReadZoneBonus(ZoneBonus& bonus);

	// Mining.cpp

	/**
	 * @brief Called when a gun hits something.
	 * @param collisionInfo What was hit, and with which ammo.
	 * @param client The player.
	 */
	void SPMunitionCollision(struct SSPMunitionCollisionInfo const& collisionInfo, ClientId& client);

	/**
	 * @brief Called when an asteroid is mined. Nothing that the client sends here is used, but the next hits of the player give something.
	 * @param clientSystemId The system.
	 * @param position Where the asteroid was.
	 * @param crateId The container for the ore.
	 * @param lootId The ore.
	 * @param count How much ore it is.
	 * @param client The player.
	 */
	void MineAsteroid(SystemId& clientSystemId, const class Vector& position, const uint& crateId, const uint& lootId, const uint& count, ClientId& client);
} // namespace Plugins::MiningControl
