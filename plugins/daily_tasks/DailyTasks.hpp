#pragma once

#include <FLHook.hpp>
#include <ranges>

namespace Plugins::DailyTasks
{
	// Loadable json configuration
	struct Config : Reflectable
	{
		std::string File() override { return "config/daily_tasks.json"; }
		int taskQuantity = 3;
		int minCreditsReward = 5000;
		int maxCreditsReward = 10000;
		std::map<std::string, std::vector<int>> itemRewardPool {
		    {{"commodity_luxury_consumer_goods"}, {{5}, {10}}}, {{"commodity_diamonds"}, {{25}, {40}}}, {{"commodity_alien_artifacts"}, {{10}, {25}}}};
		std::vector<std::string> taskTradeBaseTargets {{"li03_01_base"}, {"li03_02_base"}, {"li03_03_base"}};
		std::map<std::string, std::vector<int>> taskTradeItemTargets {
		    {{"commodity_cardamine"}, {{5}, {10}}}, {{"commodity_scrap_metal"}, {{25}, {40}}}, {{"commodity_construction_machinery"}, {{10}, {25}}}};
		std::map<std::string, std::vector<int>> taskItemAcquisitionTargets {
		    {{"commodity_optronics"}, {{3}, {5}}}, {{"commodity_super_alloys"}, {{10}, {15}}}, {{"commodity_mox_fuel"}, {{8}, {16}}}};
		std::map<std::string, std::vector<int>> taskNpcKillTargets = {{{"fc_x_grp"}, {{3}, {5}}}, {{"li_n_grp"}, {{10}, {15}}}};
		std::vector<int> taskPlayerKillTargets = {{1}, {3}};
		int resetTime = 12;
		uint taskDuration = 86400;
		bool displayMessage = true;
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
		std::map<uint, bool> playerTaskAllocationStatus;
		std::map<uint, std::vector<int>> itemRewardPool;
		std::map<uint, std::vector<int>> taskTradeItemTargets;
		std::map<uint, std::vector<int>> taskItemAcquisitionTargets;
		std::map<uint, std::vector<int>> taskNpcKillTargets;
		std::vector<uint> taskTradeBaseTargets;
		std::vector<TaskType> taskTypePool;
		std::map<CAccount*, Tasks> accountTasks;
		std::map<CAccount*, bool> tasksReset;
		bool dailyReset = false;
		std::map<uint, float> goodList;
	};
} // namespace Plugins::DailyTasks
