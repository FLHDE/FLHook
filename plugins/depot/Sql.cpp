#include "Depot.hpp"

namespace Plugins::Depot
{
	/** @brief Creates the tables if there are none yet. */
	void CreateSqlTables()
	{
		if (!global->sql.tableExists("bases"))
		{
			global->sql.exec("CREATE TABLE bases ("
			                 "id INTEGER PRIMARY KEY AUTOINCREMENT,"
			                 "baseId INTEGER NOT NULL CHECK(baseId >= 0));"
			                 "CREATE TABLE players(id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL UNIQUE,"
			                 "baseId REFERENCES bases(baseId) ON UPDATE CASCADE NOT NULL,"
			                 "accountId TEXT(32, 32) NOT NULL);"
			                 "CREATE TABLE items(id INTEGER PRIMARY KEY AUTOINCREMENT NOT NULL UNIQUE,"
			                 "quantity INTEGER NOT NULL CHECK(quantity > 0),"
			                 "playerId INTEGER REFERENCES players(id) ON UPDATE CASCADE NOT NULL,"
			                 "itemId INTEGER NOT NULL);");
			global->sql.exec("CREATE INDEX IDX_baseId ON bases(baseId);"
			                 "CREATE INDEX IDX_accountId ON players(accountId);"
			                 "CREATE INDEX IDX_item_id ON items(itemId);");
		}
	}

	/** @brief Finds a base in the database, or adds it. */
	int64 GetOrAddBase(BaseId& base)
	{
		SQLite::Statement baseId(global->sql, "SELECT id FROM bases WHERE baseId = ?;");
		baseId.bind(1, base);
		if (baseId.executeStep())
		{
			return baseId.getColumn(0).getInt64();
		}

		SQLite::Statement query(global->sql, "INSERT INTO bases (baseId) VALUES(?);");
		query.bind(1, base);
		query.exec();

		return global->sql.getLastInsertRowid();
	}

	/** @brief Finds an account in the database, or adds it. */
	int64 GetOrAddPlayer(int64 baseId, const CAccount* account)
	{
		const std::string accountName = ToNarrow(account->wszAccId);
		SQLite::Statement playerId(global->sql, "SELECT id FROM players WHERE baseId = ? AND accountId = ?;");
		playerId.bind(1, baseId);
		playerId.bind(2, accountName);
		if (playerId.executeStep())
		{
			return playerId.getColumn(0).getInt64();
		}

		SQLite::Statement query(global->sql, "INSERT INTO players (baseId, accountId) VALUES(?, ?);");
		query.bind(1, baseId);
		query.bind(2, accountName);
		query.exec();

		return global->sql.getLastInsertRowid();
	}

	/**
	 * @brief Changes how many of an item are stored.
	 * @param itemId The number of the item in the database.
	 * @param count The new number.
	 */
	void AdjustItemCount(int64 itemId, int64 count)
	{
		SQLite::Statement query(global->sql, "UPDATE items SET quantity = ? WHERE id = ?");
		query.bind(1, count);
		query.bind(2, itemId);
		query.exec();
	}

	/** @brief Finds an item that a player has stored, or adds it. */
	DepotItem GetOrAddItem(EquipId& item, int64 playerId, int64 quantity)
	{
		SQLite::Statement itemId(global->sql, "SELECT id, quantity FROM items WHERE playerId = ? AND itemId = ?;");
		itemId.bind(1, playerId);
		itemId.bind(2, item);
		if (itemId.executeStep())
		{
			auto currentId = itemId.getColumn(0).getInt64();
			auto currentQuantity = itemId.getColumn(1).getInt64();

			if (quantity > 0)
			{
				currentQuantity += quantity;
				AdjustItemCount(currentId, currentQuantity);
			}

			return {currentId, item, currentQuantity};
		}

		if (quantity <= 0)
		{
			return {0, 0};
		}

		SQLite::Statement query(global->sql, "INSERT INTO items (itemId, quantity, playerId) VALUES(?, ?, ?);");
		query.bind(1, item);
		query.bind(2, quantity);
		query.bind(3, playerId);
		query.exec();

		return {global->sql.getLastInsertRowid(), item, quantity};
	}

	/** @brief Takes an item out of the depot. */
	int64 RemoveItem(const int64& sqlId, int64 playerId, int64 quantity)
	{
		SQLite::Statement itemQuery(global->sql, "SELECT quantity FROM items WHERE playerId = ? AND id = ?;");
		itemQuery.bind(1, playerId);
		itemQuery.bind(2, sqlId);
		if (!itemQuery.executeStep())
		{
			return 0;
		}

		const auto itemCount = itemQuery.getColumn(0).getInt64();
		if (quantity >= itemCount)
		{
			SQLite::Statement query(global->sql, "DELETE FROM items WHERE id = ?;");
			query.bind(1, sqlId);
			return query.exec() ? itemCount : 0;
		}

		AdjustItemCount(sqlId, itemCount - quantity);
		return quantity;
	}

	/** @brief Finds everything that an account has stored at a base. */
	std::vector<DepotItem> GetAllItemsOnBase(int64 sqlPlayerId, int64 sqlBaseId)
	{
		std::vector<DepotItem> itemList;
		SQLite::Statement query(global->sql,
		    "SELECT items.id, itemId, quantity FROM items INNER JOIN players "
		    "ON items.playerId = players.id WHERE players.id = ? AND baseId = ? ;");
		query.bind(1, sqlPlayerId);
		query.bind(2, sqlBaseId);
		while (query.executeStep())
		{
			itemList.emplace_back(query.getColumn(0).getInt64(), query.getColumn(1).getUInt(), query.getColumn(2).getInt64());
		}
		return itemList;
	}

	/** @brief Finds everything that an account has stored. */
	std::map<uint, std::vector<DepotItem>> GetAllBases(const CAccount* account)
	{
		std::map<uint, std::vector<DepotItem>> basesWithItems;

		// An account has a separate entry in players for each base it has used.
		SQLite::Statement query(global->sql,
		    "SELECT bases.baseId, bases.id, players.id FROM bases INNER JOIN "
		    "players ON players.baseId = bases.id WHERE players.accountId = ?;");
		query.bind(1, ToNarrow(account->wszAccId));

		while (query.executeStep())
		{
			auto itemsOnBase = GetAllItemsOnBase(query.getColumn(2).getInt64(), query.getColumn(1).getInt64());

			if (!itemsOnBase.empty())
			{
				basesWithItems[query.getColumn(0).getUInt()] = itemsOnBase;
			}
		}

		return basesWithItems;
	}

} // namespace Plugins::Depot
