#include "DailyTasks.hpp"

namespace Plugins::DailyTasks
{
	/** @brief Picks a random entry. */
	uint RandomIdKey(const std::map<uint, Range>& map)
	{
		return std::next(map.begin(), Hk::Math::RandomInt(0, map.size() - 1))->first;
	}

	/**
	 * @brief Finds a text of the game.
	 * @param ids The number of the text.
	 * @return The text.
	 */
	static std::string GetName(uint ids)
	{
		return ToNarrow(Hk::Message::GetWStringFromIdS(ids));
	}

	/**
	 * @brief Creates a task to buy something.
	 * @return The task, or nothing if the item does not exist.
	 */
	static std::optional<Task> CreateBuyTask()
	{
		Task task;
		task.taskType = TaskType::GetItem;
		task.itemTarget = RandomIdKey(global->goodsToBuy);
		task.quantity = global->goodsToBuy.at(task.itemTarget).GetRandom();

		const auto item = Archetype::GetEquipment(task.itemTarget);
		if (!item)
			return std::nullopt;

		task.taskDescription = std::format("Buy {} units of {}.", task.quantity, GetName(item->iIdsName));
		return task;
	}

	/**
	 * @brief Creates a task to sell something at a base.
	 * @return The task, or nothing if the item or the base does not exist.
	 */
	static std::optional<Task> CreateSellTask()
	{
		Task task;
		task.taskType = TaskType::SellItem;
		task.baseTarget = global->basesToSellAt[Hk::Math::RandomInt(0, global->basesToSellAt.size() - 1)];
		task.itemTarget = RandomIdKey(global->goodsToSell);
		task.quantity = global->goodsToSell.at(task.itemTarget).GetRandom();

		const auto base = Universe::get_base(task.baseTarget);
		const auto item = Archetype::GetEquipment(task.itemTarget);
		if (!base || !item)
			return std::nullopt;

		task.taskDescription = std::format("Sell {} units of {} at {}.", task.quantity, GetName(item->iIdsName), GetName(base->baseIdS));
		return task;
	}

	/**
	 * @brief Creates a task to destroy ships of a faction.
	 * @return The task.
	 */
	static std::optional<Task> CreateKillNpcTask()
	{
		Task task;
		task.taskType = TaskType::KillNpc;
		task.npcFactionTarget = RandomIdKey(global->npcsToKill);
		task.quantity = global->npcsToKill.at(task.npcFactionTarget).GetRandom();

		uint factionName = 0;
		pub::Reputation::GetGroupName(task.npcFactionTarget, factionName);
		task.taskDescription = std::format("Destroy {} ships belonging to {}", task.quantity, GetName(factionName));
		return task;
	}

	/**
	 * @brief Creates a task to destroy ships of players.
	 * @return The task.
	 */
	static std::optional<Task> CreateKillPlayerTask()
	{
		Task task;
		task.taskType = TaskType::KillPlayer;
		task.quantity = global->config.playersToKill.GetRandom();
		task.taskDescription = std::format("Destroy {} player ships.", task.quantity);
		return task;
	}

	/**
	 * @brief Creates a random task.
	 * @param type What kind of task it is.
	 * @return The task, or nothing if something for it does not exist.
	 */
	static std::optional<Task> CreateTask(TaskType type)
	{
		switch (type)
		{
			case TaskType::GetItem:
				return CreateBuyTask();
			case TaskType::SellItem:
				return CreateSellTask();
			case TaskType::KillNpc:
				return CreateKillNpcTask();
			case TaskType::KillPlayer:
				return CreateKillPlayerTask();
		}
		return std::nullopt;
	}

	/** @brief Replaces the tasks of an account with new ones, and saves them. */
	void GiveNewTasks(CAccount* account)
	{
		auto& tasks = GetTasks(account);
		tasks.clear();

		std::vector<TaskType> types; // No kind comes again before there was one of each
		for (int i = 0; i < global->config.tasksPerDay && !global->taskTypePool.empty(); i++)
		{
			if (types.empty())
				types = global->taskTypePool;
			const auto type = types.begin() + Hk::Math::RandomInt(0, types.size() - 1);
			auto task = CreateTask(*type);
			types.erase(type);
			if (!task)
			{
				AddLog(LogType::Normal, LogLevel::Err, "A daily task was not created, because one of the goods or bases in daily_tasks.json does not exist.");
				continue;
			}

			task->setTime = Hk::Time::GetUnixSeconds();
			AddLog(LogType::Normal, LogLevel::Debug, std::format("New daily task for {}: {}", ToNarrow(account->wszAccId), task->taskDescription));
			tasks.push_back(*task);
		}
		SaveTasks(account);
	}

	/** @brief Gives an account new tasks if it has none, or if the time for the old ones is over. */
	void RenewOldTasks(CAccount* account)
	{
		// All tasks of a player are created at the same time
		const auto& tasks = GetTasks(account);
		if (tasks.empty() || Hk::Time::GetUnixSeconds() - tasks.front().setTime > GetDuration())
			GiveNewTasks(account);
	}
} // namespace Plugins::DailyTasks
