#pragma once

#include <FLHook.hpp>

namespace Plugins::Depot
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/depot.json"; }

		std::vector<std::string> blockedBases = {"intro1_base"};
		SETTING(blockedBases, "The depot can't be used on these bases.", Pick(GameList::Bases));

		std::vector<std::string> blockedItems = {"commodity_vips", "commodity_prisoners"};
		SETTING(blockedItems, "These items can't be put into the depot.", Pick(GameList::Goods));

		uint depositCost = 0;
		SETTING(depositCost, "What it costs to put one kind of item into the depot, in credits.", Min(0), Max(100000));

		uint withdrawCost = 0;
		SETTING(withdrawCost, "What it costs to take one kind of item out of the depot, in credits.", Min(0), Max(100000));
	};

	/** @brief Something that is in the depot. */
	struct DepotItem
	{
		int64 id;
		uint equipArchId;
		int64 quantity;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;

		SQLite::Database sql = SqlHelpers::Create("depot.sqlite");
		Config config;
		std::vector<uint> blockedBases;
		std::vector<uint> blockedItems;
	};

	extern const std::unique_ptr<Global> global;

	/** @brief Creates the tables if there are none yet. */
	void CreateSqlTables();

	/**
	 * @brief Finds a base in the database, or adds it.
	 * @param base The base.
	 * @return Its number in the database.
	 */
	int64 GetOrAddBase(BaseId& base);

	/**
	 * @brief Finds an account in the database, or adds it. An account has an entry of its own for each base.
	 * @param baseId The number of the base in the database.
	 * @param account The account.
	 * @return Its number in the database.
	 */
	int64 GetOrAddPlayer(int64 baseId, const CAccount* account);

	/**
	 * @brief Finds an item that a player has stored, or adds it.
	 * @param item The item.
	 * @param playerId The number of the account in the database.
	 * @param quantity How many are added. If it is 0, the item is only looked for.
	 * @return The item with its number in the database.
	 */
	DepotItem GetOrAddItem(EquipId& item, int64 playerId, int64 quantity = 0);

	/**
	 * @brief Takes an item out of the depot.
	 * @param sqlId The number of the item in the database.
	 * @param playerId The number of the account in the database.
	 * @param quantity How many.
	 * @return How many were taken.
	 */
	int64 RemoveItem(const int64& sqlId, int64 playerId, int64 quantity);

	/**
	 * @brief Finds everything that an account has stored at a base.
	 * @param sqlPlayerId The number of the account in the database.
	 * @param sqlBaseId The number of the base in the database.
	 * @return The items.
	 */
	std::vector<DepotItem> GetAllItemsOnBase(int64 sqlPlayerId, int64 sqlBaseId);

	/**
	 * @brief Finds everything that an account has stored.
	 * @param account The account.
	 * @return The items for each base.
	 */
	std::map<uint, std::vector<DepotItem>> GetAllBases(const CAccount* account);
} // namespace Plugins::Depot
