#include "Hangar.h"

namespace Plugins::Hangar
{
	void CreateSqlTable()
	{
		global->sql.exec("CREATE TABLE IF NOT EXISTS ships ("
		                 "id INTEGER PRIMARY KEY,"
		                 "account TEXT NOT NULL,"
		                 "characterFile TEXT NOT NULL,"
		                 "base INTEGER NOT NULL,"
		                 "ship INTEGER NOT NULL,"
		                 "equipment TEXT NOT NULL,"
		                 "weaponGroups TEXT NOT NULL);"
		                 "CREATE INDEX IF NOT EXISTS IDX_account ON ships(account);");
	}

	static std::string WriteEquipment(const EquipDescVector& equipment)
	{
		auto items = nlohmann::json::array();
		for (const auto& item : equipment.equip)
		{
			items.push_back({
			    {"id", item.iArchId},
			    {"hardpoint", item.is_internal() ? "" : item.szHardPoint.value},
			    {"mounted", item.bMounted},
			    {"count", item.iCount},
			    {"health", item.fHealth},
			});
		}
		return items.dump();
	}

	static EquipDescVector ReadEquipment(const std::string& text)
	{
		EquipDescVector equipment;
		for (const auto& item : nlohmann::json::parse(text))
		{
			// A mod could have removed it since then.
			const uint id = item["id"];
			if (!Archetype::GetEquipment(id))
				continue;

			EquipDesc equip;
			equip.set_arch_id(id);
			equip.set_count(item["count"]);
			equip.set_status(item["health"]);
			equip.set_equipped(item["mounted"]);
			if (const std::string hardpoint = item["hardpoint"]; hardpoint.empty())
				equip.make_internal();
			else
				equip.set_hardpoint({StringAlloc(hardpoint.c_str(), false)});
			equipment.add_equipment_item(equip, false);
		}
		return equipment;
	}

	static std::string GetAccount(const CAccount* account)
	{
		return wstos(account->wszAccId);
	}

	/// The name of the character's file, because it can't have letters that the database doesn't know.
	static std::string GetFile(const std::wstring& character)
	{
		return wstos(Hk::Client::GetCharFileName(character, true).value());
	}

	static std::string GetFile(ClientId client)
	{
		return GetFile(Hk::Client::GetCharacterNameByID(client).value());
	}

	std::vector<Ship> GetShips(ClientId client)
	{
		SQLite::Statement query(
		    global->sql, "SELECT id, base, ship, equipment, weaponGroups FROM ships WHERE account = ? AND (characterFile = ? OR ?) ORDER BY id;");
		query.bind(1, GetAccount(Players[client].Account));
		query.bind(2, GetFile(client));
		query.bind(3, global->config.owner == Owner::Account);

		std::vector<Ship> ships;
		while (query.executeStep())
		{
			ships.push_back({query.getColumn(0).getInt64(),
			    query.getColumn(1).getUInt(),
			    query.getColumn(2).getUInt(),
			    ReadEquipment(query.getColumn(3).getString()),
			    query.getColumn(4).getString()});
		}
		return ships;
	}

	void ChangeShips(ClientId client, const Ship* stored, const Ship* taken)
	{
		SQLite::Transaction transaction(global->sql);
		if (taken)
		{
			SQLite::Statement query(global->sql, "DELETE FROM ships WHERE id = ?;");
			query.bind(1, taken->id);
			query.exec();
		}
		if (stored)
		{
			SQLite::Statement query(global->sql, "INSERT INTO ships (account, characterFile, base, ship, equipment, weaponGroups) VALUES (?, ?, ?, ?, ?, ?);");
			query.bind(1, GetAccount(Players[client].Account));
			query.bind(2, GetFile(client));
			query.bind(3, stored->base);
			query.bind(4, stored->archetype);
			query.bind(5, WriteEquipment(stored->equipment));
			query.bind(6, stored->weaponGroups);
			query.exec();
		}
		transaction.commit();
	}

	void MoveCharacter(CAccount* const& oldAccount, const std::wstring& oldName, CAccount* const& newAccount, const std::wstring& newName)
	{
		// If the ships belong to the account, they stay there.
		const bool moveShips = global->config.owner == Owner::Character;
		SQLite::Statement query(global->sql, "UPDATE ships SET characterFile = ?, account = ? WHERE account = ? AND characterFile = ?;");
		query.bind(1, GetFile(newName));
		query.bind(2, GetAccount(moveShips ? newAccount : oldAccount));
		query.bind(3, GetAccount(oldAccount));
		query.bind(4, GetFile(oldName));
		query.exec();
	}
} // namespace Plugins::Hangar
