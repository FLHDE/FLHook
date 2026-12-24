#include "DailyTasks.hpp"

namespace Plugins::DailyTasks
{
	uint RandomIdKey(const std::map<uint, Range>& map)
	{
		return std::next(map.begin(), Hk::Math::RandomInt(0, map.size() - 1))->first;
	}

	static std::string GetName(uint ids)
	{
		return wstos(Hk::Message::GetWStringFromIdS(ids));
	}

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

	static std::optional<Task> CreateKillPlayerTask()
	{
		Task task;
		task.taskType = TaskType::KillPlayer;
		task.quantity = global->config->playersToKill.GetRandom();
		task.taskDescription = std::format("Destroy {} player ships.", task.quantity);
		return task;
	}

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

	/** @ingroup DailyTasks
	 * @brief Replaces the tasks of an account with new ones, and saves them.
	 */
	void GiveNewTasks(CAccount* account)
	{
		auto& tasks = GetTasks(account);
		tasks.clear();

		for (int i = 0; i < global->config->tasksPerDay && !global->taskTypePool.empty(); i++)
		{
			auto task = CreateTask(global->taskTypePool[Hk::Math::RandomInt(0, global->taskTypePool.size() - 1)]);
			if (!task)
			{
				AddLog(LogType::Normal, LogLevel::Err, "A daily task was not created, because one of the goods or bases in daily_tasks.json does not exist.");
				continue;
			}

			task->setTime = Hk::Time::GetUnixSeconds();
			AddLog(LogType::Normal, LogLevel::Debug, std::format("New daily task for {}: {}", wstos(account->wszAccId), task->taskDescription));
			tasks.push_back(*task);
		}
		SaveTasks(account);
	}

	/** @ingroup DailyTasks
	 * @brief Gives an account new tasks if it has none, or if the time for the old ones is over.
	 */
	void RenewOldTasks(CAccount* account)
	{
		// All tasks of a player are created at the same time
		const auto& tasks = GetTasks(account);
		if (tasks.empty() || Hk::Time::GetUnixSeconds() - tasks.front().setTime > GetDuration())
			GiveNewTasks(account);
	}
} // namespace Plugins::DailyTasks
