#pragma once

#include <FLHook.hpp>

namespace Plugins::DailyTasks
{
	// Loadable json configuration
	struct Config : Reflectable
	{
		std::string File() override { return "config/daily_tasks.json"; }
		int tasksPerDay = 3;
		uint hoursToComplete = 24;
		int resetHour = 12;
		bool showOnLogin = true;

		Range creditsReward = {5000, 10000};
		std::map<std::string, Range> itemRewards = {
		    {"commodity_luxury_consumer_goods", {5, 10}}, {"commodity_diamonds", {25, 40}}, {"commodity_alien_artifacts", {10, 25}}};

		std::map<std::string, Range> goodsToBuy = {{"commodity_optronics", {3, 5}}, {"commodity_super_alloys", {10, 15}}, {"commodity_mox_fuel", {8, 16}}};
		std::map<std::string, Range> goodsToSell = {
		    {"commodity_cardamine", {5, 10}}, {"commodity_scrap_metal", {25, 40}}, {"commodity_construction_machinery", {10, 25}}};
		std::vector<std::string> basesToSellAt = {"li03_01_base", "li03_02_base", "li03_03_base"};
		std::map<std::string, Range> npcsToKill = {{"fc_x_grp", {3, 5}}, {"li_n_grp", {10, 15}}};
		Range playersToKill = {1, 3};
	};

	enum class TaskType
	{
		GetItem,
		KillNpc,
		KillPlayer,
		SellItem
	};

	struct Task : Reflectable
	{
		TaskType taskType = TaskType::GetItem;
		int quantity = 0;
		int quantityCompleted = 0;
		uint itemTarget = 0;
		uint baseTarget = 0;
		uint npcFactionTarget = 0;
		std::string taskDescription;
		bool isCompleted = false;
		uint setTime = 0;
	};

	struct Tasks : Reflectable
	{
		std::vector<Task> tasks;
	};

	struct Global
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, Range> itemRewards;
		std::map<uint, Range> goodsToBuy;
		std::map<uint, Range> goodsToSell;
		std::vector<uint> basesToSellAt;
		std::map<uint, Range> npcsToKill;
		std::vector<TaskType> taskTypePool;
		std::map<CAccount*, Tasks> accountTasks;
		//! The accounts that have already used /tasks reset today
		std::set<CAccount*> tasksReset;
		uint day = 0;
		std::map<uint, float> goodList;
	};
	extern const std::unique_ptr<Global> global;

	// DailyTasks.cpp
	std::vector<Task>& GetTasks(CAccount* account);
	void SaveTasks(CAccount* account);
	//! How long players have to complete their tasks, in seconds
	uint GetDuration();

	// NewTasks.cpp
	//! Picks a random key from a map
	uint RandomIdKey(const std::map<uint, Range>& map);
	void GiveNewTasks(CAccount* account);
	void RenewOldTasks(CAccount* account);

	// Progress.cpp
	void GetGoodBaseValues();
	void ShipDestroyed(DamageList** damage, const DWORD** ecx, const uint& kill);
	void ItemSold(const struct SGFGoodSellInfo& gsi, ClientId& client);
	void ItemPurchased(SGFGoodBuyInfo const& gbi, ClientId& client);
} // namespace Plugins::DailyTasks
