#include "DailyTasks.hpp"

namespace Plugins::DailyTasks
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		const auto toIds = [](const std::map<std::string, Range>& amounts, auto toId) {
			std::map<uint, Range> ids;
			for (const auto& [nickname, amount] : amounts)
				ids[toId(nickname.c_str())] = amount;
			return ids;
		};
		const auto& settings = global->config;
		global->itemRewards = toIds(settings.itemRewards, CreateID);
		global->goodsToBuy = toIds(settings.goodsToBuy, CreateID);
		global->goodsToSell = toIds(settings.goodsToSell, CreateID);
		global->npcsToKill = toIds(settings.npcsToKill, MakeId);
		global->basesToSellAt = CreateIDs(settings.basesToSellAt);

		// There are only tasks of the types that have something to choose from
		global->taskTypePool.clear();
		if (!global->goodsToBuy.empty())
			global->taskTypePool.emplace_back(TaskType::GetItem);
		if (!global->npcsToKill.empty())
			global->taskTypePool.emplace_back(TaskType::KillNpc);
		if (settings.playersToKill.maximum > 0)
			global->taskTypePool.emplace_back(TaskType::KillPlayer);
		if (!global->goodsToSell.empty() && !global->basesToSellAt.empty())
			global->taskTypePool.emplace_back(TaskType::SellItem);

		if (global->taskTypePool.empty())
		{
			AddLog(LogType::Normal, LogLevel::Err, "No tasks have been defined in daily_tasks.json. No daily tasks will be generated.");
			return;
		}

		AddLog(LogType::Normal,
		    LogLevel::Info,
		    std::format("{} possible random daily tasks have been loaded into the pool.", static_cast<int>(global->taskTypePool.size())));
	}

	/**
	 * @brief Finds the file with the tasks of an account.
	 * @param account The account.
	 * @return The path.
	 */
	static std::string GetTaskFile(const CAccount* account)
	{
		return Hk::Client::GetAccountFolder(account) + "daily_tasks.json";
	}

	std::vector<Task>& GetTasks(CAccount* account)
	{
		const auto [entry, isNew] = global->accountTasks.try_emplace(account);
		if (isNew)
			entry->second = Serializer::JsonToObject<Tasks>(GetTaskFile(account), true);
		return entry->second.tasks;
	}

	void SaveTasks(CAccount* account)
	{
		Tasks tasks;
		tasks.tasks = GetTasks(account);
		Serializer::SaveToJson(tasks, GetTaskFile(account));
	}

	/**
	 * @brief Saves the tasks when a player docks.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void BaseEnter([[maybe_unused]] BaseId& baseId, ClientId& client)
	{
		SaveTasks(Hk::Client::GetAccountByClientID(client));
	}

	uint GetDuration()
	{
		return global->config.hoursToComplete * 3600;
	}

	/**
	 * @brief Shows a player their tasks.
	 * @param client The player.
	 */
	static void PrintTasks(ClientId client)
	{
		PrintUserCmdText(client, L"Your daily tasks:");
		for (const auto& task : GetTasks(Hk::Client::GetAccountByClientID(client)))
		{
			const auto description = stows(task.taskDescription);
			if (task.isCompleted)
			{
				PrintUserCmdText(client, description + L" | Completed");
				continue;
			}

			// The old tasks are only replaced once an hour
			const uint age = std::min(Hk::Time::GetUnixSeconds() - task.setTime, GetDuration());
			PrintUserCmdText(client,
			    std::format(L"{} | Expires in {} hours | {}/{} remaining.",
			        description,
			        (GetDuration() - age + 3599) / 3600, // rounded up
			        task.quantity - task.quantityCompleted,
			        task.quantity));
		}
	}

	/**
	 * @brief Shows the tasks when a player selects a character.
	 * @param charFilename The character file.
	 * @param client The player.
	 */
	void DisplayTasksOnLaunch([[maybe_unused]] const std::string_view& charFilename, ClientId& client)
	{
		if (global->config.showOnLogin)
		{
			PrintTasks(client);
			PrintUserCmdText(client, L"To view this list again, type /tasks.");
		}
	}

	/** @brief Lets players reset their tasks again if a new day has started, and replaces the tasks that are too old. Is called once per hour. */
	void OnTimer()
	{
		const uint day = (Hk::Time::GetUnixSeconds() - global->config.resetHour * 3600) / (24 * 3600);
		if (day != global->day)
		{
			global->day = day;
			global->tasksReset.clear();
		}

		for (const auto& player : Hk::Admin::GetPlayers())
			RenewOldTasks(Hk::Client::GetAccountByClientID(player.client));
	}

	const std::vector<Timer> timers = {{OnTimer, 3600}};

	/**
	 * @brief The command /tasks: lists the tasks of today.
	 * @param client The player.
	 */
	void UserCmdShowDailyTasks(ClientId client)
	{
		PrintTasks(client);
	}

	/**
	 * @brief The command /tasks reset: gives the player other tasks if they have not completed one yet.
	 * @param client The player.
	 */
	void UserCmdResetDailyTasks(ClientId client)
	{
		auto* account = Hk::Client::GetAccountByClientID(client);
		if (std::ranges::any_of(GetTasks(account), &Task::isCompleted))
		{
			PrintUserCmdText(client, L"You have already completed one of your tasks, so you can't get other ones.");
			return;
		}

		if (!global->tasksReset.insert(account).second)
		{
			PrintUserCmdText(client, std::format(L"You have already got other tasks today. You can do this again after {}:00 UTC.", global->config.resetHour));
			return;
		}

		GiveNewTasks(account);
		PrintTasks(client);
	}

	/**
	 * @brief Gives a player new tasks when they log in, if they have none or if the time for the old ones is over.
	 * @param login The account and the password of the player.
	 * @param client The player.
	 */
	void OnLogin([[maybe_unused]] struct SLoginInfo const& login, ClientId& client)
	{
		RenewOldTasks(Hk::Client::GetAccountByClientID(client));
	}

	const std::vector commands = {
	    PlayerCommand(L"/tasks", L"", UserCmdShowDailyTasks, L"Lists your daily tasks."),
	    PlayerCommand(
	        L"/tasks reset", L"", UserCmdResetDailyTasks, L"Gives you other tasks. This works once a day, and only if you have not completed one yet."),
	};
} // namespace Plugins::DailyTasks

using namespace Plugins::DailyTasks;

REFL_AUTO(type(Config), field(tasksPerDay, AttrHelp("How many tasks a player gets each day.")),
    field(hoursToComplete, AttrHelp("How many hours a player has to complete the tasks.")),
    field(resetHour, AttrMin {0}, AttrMax {23}, AttrHelp("The hour of the day at which players can use /tasks reset again, from 0 to 23 in UTC.")),
    field(showOnLogin, AttrHelp("Shows players their tasks when they log in.")),
    field(creditsReward, AttrHelp("What a completed task brings, in credits. The amount is chosen between these two.")),
    field(itemRewards, AttrPick(GameList::Goods), AttrHelp("A completed task also brings one of these. The amount is chosen between the two numbers.")),
    field(goodsToBuy, AttrPick(GameList::Goods), AttrHelp("For tasks to buy something, on any base. Without anything here there are no such tasks.")),
    field(goodsToSell, AttrPick(GameList::Goods), AttrHelp("For tasks to sell something on a certain base. Without anything here there are no such tasks.")),
    field(basesToSellAt, AttrPick(GameList::Bases), AttrHelp("The bases for these tasks.")),
    field(npcsToKill, AttrPick(GameList::Factions), AttrHelp("For tasks to destroy NPCs of a faction. Without anything here there are no such tasks.")),
    field(playersToKill, AttrHelp("How many players have to be killed for the tasks to kill players. With 0, there are no such tasks.")));

REFL_AUTO(type(Tasks), field(tasks));

REFL_AUTO(type(Task), field(taskType), field(quantity), field(itemTarget), field(baseTarget), field(npcFactionTarget), field(taskDescription),
    field(isCompleted), field(setTime), field(quantityCompleted));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Daily Tasks");
	pi->shortName("daily_tasks");
	pi->description("Gives every player some random tasks each day, for example to deliver goods or to destroy ships of a faction, and a reward for each.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &GetGoodBaseValues, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Login, &OnLogin, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodBuy, &ItemPurchased, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodSell, &ItemSold, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &DisplayTasksOnLaunch);
}
