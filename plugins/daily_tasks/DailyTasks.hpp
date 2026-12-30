#pragma once

#include <FLHook.hpp>

namespace Plugins::DailyTasks
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/daily_tasks.json"; }

		int tasksPerDay = 3;
		SETTING(tasksPerDay, "How many tasks a player gets each day.");

		uint hoursToComplete = 24;
		SETTING(hoursToComplete, "How many hours a player has to complete the tasks.");

		int resetHour = 0;
		SETTING(resetHour, "The hour of the day at which players can use /tasks reset again, from 0 to 23 in UTC.", Min(0), Max(23));

		bool showOnLogin = true;
		SETTING(showOnLogin, "Tells players that they have tasks when they first log in with a character each day.");

		Range creditsReward = {5000, 10000};
		SETTING(creditsReward, "What a completed task brings, in credits. The amount is chosen between these two.");

		std::map<std::string, Range> itemRewards = {
		    {"commodity_luxury_consumer_goods", {5, 10}}, {"commodity_diamonds", {25, 40}}, {"commodity_alien_artifacts", {10, 25}}};
		SETTING(itemRewards, "A completed task also brings one of these. The amount is chosen between the two numbers.", Pick(GameList::Goods));

		std::map<std::string, Range> goodsToBuy = {{"commodity_optronics", {3, 5}}, {"commodity_super_alloys", {10, 15}}, {"commodity_mox_fuel", {8, 16}}};
		SETTING(goodsToBuy, "For tasks to buy something, on any base. Without anything here there are no such tasks.", Pick(GameList::Goods));

		std::map<std::string, Range> goodsToSell = {
		    {"commodity_cardamine", {5, 10}}, {"commodity_scrap_metal", {25, 40}}, {"commodity_construction_machinery", {10, 25}}};
		SETTING(goodsToSell, "For tasks to sell something on a certain base. Without anything here there are no such tasks.", Pick(GameList::Goods));

		std::vector<std::string> basesToSellAt = {"li03_01_base", "li03_02_base", "li03_03_base"};
		SETTING(basesToSellAt, "The bases for these tasks.", Pick(GameList::Bases));

		std::map<std::string, Range> npcsToKill = {{"fc_lr_grp", {10, 15}}, {"fc_x_grp", {3, 5}}};
		SETTING(npcsToKill, "For tasks to destroy NPCs of a faction. Without anything here there are no such tasks.", Pick(GameList::Factions));

		Range playersToKill = {0, 0};
		SETTING(playersToKill, "How many players have to be killed for the tasks to kill players. With 0, there are no such tasks.");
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
		SETTING(taskType);
		int quantity = 0;
		SETTING(quantity);
		int quantityCompleted = 0;
		SETTING(quantityCompleted);
		uint itemTarget = 0;
		SETTING(itemTarget);
		uint baseTarget = 0;
		SETTING(baseTarget);
		uint npcFactionTarget = 0;
		SETTING(npcFactionTarget);
		std::string taskDescription;
		SETTING(taskDescription);
		bool isCompleted = false;
		SETTING(isCompleted);
		uint setTime = 0;
		SETTING(setTime);
	};

	/** @brief The tasks of an account, as they are in its file. */
	struct Tasks : Reflectable
	{
		std::vector<Task> tasks;
		SETTING(tasks);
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
		// The files of the characters who have already been told today that they have tasks
		std::set<std::string> charactersTold;
		uint day = 0;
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

	/**
	 * @brief Called when a ship was destroyed. Counts it for the tasks of the killer.
	 * @param damage The damage that has destroyed the ship.
	 * @param inspect The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** inspect, const uint& kill);

	/**
	 * @brief Called when a player sells something. Counts it for their tasks.
	 * @param sellInfo What is sold.
	 * @param client The player.
	 */
	void ItemSold(const struct SGFGoodSellInfo& sellInfo, ClientId& client);

	/**
	 * @brief Called when a player buys something. Counts it for their tasks.
	 * @param buyInfo What is bought.
	 * @param client The player.
	 */
	void ItemPurchased(SGFGoodBuyInfo const& buyInfo, ClientId& client);
} // namespace Plugins::DailyTasks
