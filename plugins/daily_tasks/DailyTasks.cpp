/**
 * @date 2024
 * @author IrateRedKite
 * @defgroup DailyTasks Daily Tasks
 * @brief
 * The plugin assigns randomly generated tasks to players that they can complete for a reward.
 *
 * @paragraph cmds Player Commands
 * - tasks - Shows the current tasks assigned to the player's account, time remaining and completion status.
 * - tasks reset - Resets and rerolls the player's assigned tasks. This can be done once per day.
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no optional dependencies.
 */

// Includes
#include "DailyTasks.hpp"

namespace Plugins::DailyTasks
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		// Load JSON config
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(std::move(config));

		// Convert the config inputs into something we can work with.
		const auto toIds = [](const std::map<std::string, Range>& amounts, auto toId) {
			std::map<uint, Range> ids;
			for (const auto& [nickname, amount] : amounts)
				ids[toId(nickname.c_str())] = amount;
			return ids;
		};
		const auto& settings = *global->config;
		global->itemRewards = toIds(settings.itemRewards, CreateID);
		global->goodsToBuy = toIds(settings.goodsToBuy, CreateID);
		global->goodsToSell = toIds(settings.goodsToSell, CreateID);
		global->npcsToKill = toIds(settings.npcsToKill, MakeId);
		global->basesToSellAt.clear();
		for (const auto& base : settings.basesToSellAt)
			global->basesToSellAt.emplace_back(CreateID(base.c_str()));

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

		// Check if taskTypePool is empty after these checks and if so throw an error in the console.
		if (global->taskTypePool.empty())
		{
			AddLog(LogType::Normal, LogLevel::Err, "No tasks have been defined in daily_tasks.json. No daily tasks will be generated.");
			return;
		}

		AddLog(LogType::Normal,
		    LogLevel::Info,
		    std::format("{} possible random daily tasks have been loaded into the pool.", static_cast<int>(global->taskTypePool.size())));
	}

	static std::string GetTaskFile(const CAccount* account)
	{
		return Hk::Client::GetAccountFolder(account) + "daily_tasks.json";
	}

	/** @ingroup DailyTasks
	 * @brief Returns the tasks of an account. The first time, they are read from its file.
	 */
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

	/** @ingroup DailyTasks
	 * @brief Hook OnBaseEnter to save any task updates to the user's config.json file.
	 */
	void BaseEnter([[maybe_unused]] BaseId& baseId, ClientId& client)
	{
		SaveTasks(Hk::Client::GetAccountByClientID(client));
	}

	//! How long players have to complete their tasks, in seconds
	uint GetDuration()
	{
		return global->config->hoursToComplete * 3600;
	}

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

	/** @ingroup DailyTasks
	 * @brief Hook on PlayerLaunch to display the task list when the player undocks.
	 */
	void DisplayTasksOnLaunch([[maybe_unused]] const std::string_view& charFilename, ClientId& client)
	{
		if (global->config->showOnLogin)
		{
			PrintTasks(client);
			PrintUserCmdText(client, L"To view this list again, type /tasks.");
		}
	}

	/** @ingroup DailyTasks
	 * @brief Once an hour: lets players reset their tasks again if a new day has started, and replaces the tasks that are too old.
	 */
	void OnTimer()
	{
		const uint day = (Hk::Time::GetUnixSeconds() - global->config->resetHour * 3600) / (24 * 3600);
		if (day != global->day)
		{
			global->day = day;
			global->tasksReset.clear();
		}

		for (const auto& player : Hk::Admin::GetPlayers())
			RenewOldTasks(Hk::Client::GetAccountByClientID(player.client));
	}

	const std::vector<Timer> timers = {{OnTimer, 3600}};

	/** @ingroup DailyTasks
	 * @brief A user command to show the tasks a player currently has and their status.
	 */
	void UserCmdShowDailyTasks(ClientId client)
	{
		PrintTasks(client);
	}

	/** @ingroup DailyTasks
	 * @brief A user command to reset the user's tasks and reroll them if they have not already started to complete them.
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
			PrintUserCmdText(client, std::format(L"You have already got other tasks today. You can do this again after {}:00 UTC.", global->config->resetHour));
			return;
		}

		GiveNewTasks(account);
		PrintTasks(client);
	}

	/** @ingroup DailyTasks
	 * @brief Hook on Login to load a player's tasks, and to give them new ones if they don't have any or if the time for the old ones is over.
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

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Daily Tasks");
	pi->shortName("daily_tasks");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &GetGoodBaseValues, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Login, &OnLogin, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodBuy, &ItemPurchased, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodSell, &ItemSold, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &DisplayTasksOnLaunch);
}
