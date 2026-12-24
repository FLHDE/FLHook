#pragma once

#include <FLHook.hpp>

namespace Plugins::DailyTasks
{
	/** @brief The settings of the plugin. */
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

	/** @brief What has to be done for a task. */
	enum class TaskType
	{
		GetItem,
		KillNpc,
		KillPlayer,
		SellItem
	};

	/** @brief A task of a player. */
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

	/** @brief The tasks of an account, as they are in its file. */
	struct Tasks : Reflectable
	{
		std::vector<Task> tasks;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, Range> itemRewards;
		std::map<uint, Range> goodsToBuy;
		std::map<uint, Range> goodsToSell;
		std::vector<uint> basesToSellAt;
		std::map<uint, Range> npcsToKill;
		std::vector<TaskType> taskTypePool;
		std::map<CAccount*, Tasks> accountTasks;
		// The accounts that have already used /tasks reset today
		std::set<CAccount*> tasksReset;
		uint day = 0;
		std::map<uint, float> goodList;
	};
	extern const std::unique_ptr<Global> global;

	// DailyTasks.cpp

	/**
	 * @brief Finds the tasks of an account. The first time, they are read from its file.
	 * @param account The account.
	 * @return The tasks.
	 */
	std::vector<Task>& GetTasks(CAccount* account);

	/**
	 * @brief Saves the tasks of an account.
	 * @param account The account.
	 */
	void SaveTasks(CAccount* account);

	/**
	 * @brief Finds how long players have to complete their tasks.
	 * @return The time in seconds.
	 */
	uint GetDuration();

	// NewTasks.cpp

	/**
	 * @brief Picks a random entry.
	 * @param map The entries.
	 * @return The key of the entry.
	 */
	uint RandomIdKey(const std::map<uint, Range>& map);

	/**
	 * @brief Replaces the tasks of an account with new ones, and saves them.
	 * @param account The account.
	 */
	void GiveNewTasks(CAccount* account);

	/**
	 * @brief Gives an account new tasks if it has none, or if the time for the old ones is over.
	 * @param account The account.
	 */
	void RenewOldTasks(CAccount* account);

	// Progress.cpp

	/** @brief Finds what the items cost that players can get as a reward. */
	void GetGoodBaseValues();

	/**
	 * @brief Called when a ship was destroyed. Counts it for the tasks of the killer.
	 * @param damage The damage that has destroyed the ship.
	 * @param ecx The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** ecx, const uint& kill);

	/**
	 * @brief Called when a player sells something. Counts it for their tasks.
	 * @param gsi What is sold.
	 * @param client The player.
	 */
	void ItemSold(const struct SGFGoodSellInfo& gsi, ClientId& client);

	/**
	 * @brief Called when a player buys something. Counts it for their tasks.
	 * @param gbi What is bought.
	 * @param client The player.
	 */
	void ItemPurchased(SGFGoodBuyInfo const& gbi, ClientId& client);
} // namespace Plugins::DailyTasks
