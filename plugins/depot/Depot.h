#pragma once

#include <FLHook.hpp>

namespace Plugins::Depot
{
	struct Config final : Reflectable
	{
		std::string File() override { return "config/depot.json"; }
		std::vector<std::string> restrictedBases;
		std::vector<uint> restrictedBasesHashed;
		std::vector<std::string> restrictedItems;
		std::vector<uint> restrictedItemsHashed;
		uint costPerStackWithdraw = 0;
		uint costPerStackStore = 0;
	};

	struct DepotItem
	{
		int64 id;
		uint equipArchId;
		int64 quantity;
	};

	//! Global data for this plugin
	struct Global final
	{
		// Other fields
		ReturnCode returnCode = ReturnCode::Default;

		SQLite::Database sql = SqlHelpers::Create("depot.sqlite");
		Config config;
	};

	extern const std::unique_ptr<Global> global;

	void CreateSqlTables();
	int64 GetOrAddBase(BaseId& base);
	int64 GetOrAddPlayer(int64 baseId, const CAccount* acc);
	DepotItem GetOrAddItem(EquipId& item, int64 playerId, int64 quantity = 0);
	int64 RemoveItem(const int64& sqlId, int64 playerId, int64 quantity);
	std::vector<DepotItem> GetAllItemsOnBase(int64 sqlPlayerId, int64 sqlBaseId);
	//! Every base where this account has something stored, by the id that Freelancer uses for the base.
	std::map<uint, std::vector<DepotItem>> GetAllBases(const CAccount* acc);
} // namespace Plugins::Depot
