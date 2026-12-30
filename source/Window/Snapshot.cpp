#include "Window/Snapshot.hpp"
#include "Commands/Commands.hpp"
#include "Features/Heartbeat.hpp"
#include "Features/ShutdownTimer.hpp"

namespace Window
{
	/** @brief Finds an admin command. */
	const CommandView* Snapshot::FindCommand(const std::wstring& name) const
	{
		if (!catalog)
			return nullptr;
		const auto command = std::ranges::find(catalog->commands, name, &CommandView::name);
		return command == catalog->commands.end() ? nullptr : &*command;
	}

	/** @brief Finds the things of one kind. */
	const std::vector<GameListItem>& Snapshot::GetList(GameList list) const
	{
		if (list == GameList::PlayerCommands && catalog)
			return catalog->playerCommands;
		static const std::vector<GameListItem> empty;
		return gameLists ? gameLists->Get(list) : empty;
	}

	/**
	 * @brief Compares two nicknames. The lists are sorted like this.
	 * @param left The first one.
	 * @param right The second one.
	 * @return True if the first one comes before the second one.
	 */
	static bool IsNicknameBefore(const std::string& left, const std::string& right)
	{
		return _stricmp(left.c_str(), right.c_str()) < 0;
	}

	/** @brief Finds something of the game by its nickname. */
	const GameListItem* Snapshot::Find(GameList list, const std::wstring& nickname) const
	{
		const auto name = ToNarrow(nickname);
		const auto& items = GetList(list);
		const auto item = std::ranges::lower_bound(items, name, IsNicknameBefore, &GameListItem::nickname);
		return item == items.end() || IsNicknameBefore(name, item->nickname) ? nullptr : &*item;
	}

	/** @brief Finds something of the game by its ID. */
	const GameListItem* Snapshot::Find(GameList list, uint id) const
	{
		const auto& items = GetList(list);
		const auto item = std::ranges::find(items, id, &GameListItem::id);
		return item == items.end() ? nullptr : &*item;
	}

	/** @brief Finds the name that players see. */
	std::wstring Snapshot::GetName(GameList list, const std::wstring& nickname) const
	{
		const auto* item = Find(list, nickname);
		return item && !item->name.empty() ? item->name : nickname;
	}

	/** @brief Finds the name that players see. */
	std::wstring Snapshot::GetName(GameList list, uint id) const
	{
		const auto* item = Find(list, id);
		if (!item)
			return std::format(L"{} (unknown)", id);
		return item->name.empty() ? ToWide(item->nickname) : item->name;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Taking it. All of this runs on the thread of the game.
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds the arguments of a command, with their names from the usage, e.g. "<charname> <amount>".
	 * @param command The command.
	 * @return The arguments.
	 */
	static std::vector<ArgumentView> GetArguments(const Command& command)
	{
		std::vector<ArgumentView> arguments;
		size_t position = 0;
		for (const auto& info : command.arguments)
		{
			const auto start = command.usage.find_first_of(L"<[", position);
			position = command.usage.find_first_of(L">]", start);
			arguments.emplace_back(start < position ? command.usage.substr(start + 1, position - start - 1) : L"", info);
		}
		return arguments;
	}

	/**
	 * @brief Adds the admin commands of a plugin, except those that nobody can use in the window.
	 * @param catalog Receives the commands.
	 * @param owner The name of the plugin.
	 * @param commands The commands.
	 */
	static void AddCommands(Catalog& catalog, const std::string& owner, const std::vector<Command>& commands)
	{
		for (const auto& command : commands)
		{
			const auto& name = command.names.front();
			// Plugins come first, because they can replace a command of FLHook
			if (command.isOnlyInGame || command.isOnlyForPrograms || std::ranges::find(catalog.commands, name, &CommandView::name) != catalog.commands.end())
				continue;
			catalog.commands.emplace_back(owner, name, command.description, GetArguments(command), command.canBeUndone);
		}
	}

	/**
	 * @brief Adds the commands for players, for the setting that switches them off.
	 * @param catalog Receives the commands.
	 * @param commands The commands.
	 */
	static void AddPlayerCommands(Catalog& catalog, const std::vector<Command>& commands)
	{
		const auto add = [&items = catalog.playerCommands](const std::string& name, const std::wstring& description) {
			if (std::ranges::find(items, name, &GameListItem::nickname) == items.end())
				items.emplace_back(name, description);
		};
		for (const auto& command : commands)
		{
			const auto name = ToNarrow(command.names.front());
			if (const auto space = name.find(' '); space != std::string::npos)
				add(name.substr(0, space), L"all commands that start with this");
			if (command.partOf.empty())
				add(name, command.description);
		}
	}

	/**
	 * @brief Collects the commands and settings of FLHook and all plugins.
	 * @return The commands and settings.
	 */
	static std::shared_ptr<const Catalog> TakeCatalog()
	{
		static const auto coreSettings = std::make_shared<const SettingsView>("FLHook", "", FLHookConfig::Get()->File(), DescribeSettings());

		auto catalog = std::make_shared<Catalog>();
		catalog->settings.push_back(coreSettings);
		for (const auto& plugin : PluginManager::GetRef())
		{
			if (plugin->adminCommands)
				AddCommands(*catalog, plugin->name, *plugin->adminCommands);
			if (plugin->commands)
				AddPlayerCommands(*catalog, *plugin->commands);
			if (const auto& info = *plugin->info; !info.settingsFile_.empty())
			{
				catalog->settings.push_back(std::make_shared<const SettingsView>(plugin->name, plugin->shortName, info.settingsFile_, info.settings_));
			}
		}
		AddCommands(*catalog, "FLHook", GetCoreAdminCommands());
		AddPlayerCommands(*catalog, GetCorePlayerCommands());
		std::ranges::sort(catalog->playerCommands, IsNicknameBefore, &GameListItem::nickname);
		return catalog;
	}

	/**
	 * @brief Finds out what a plugin does that is not loaded. Its file is only read again if it has changed.
	 * @param file The DLL in the folder of the plugins.
	 * @return The description.
	 */
	static const PluginDescription& GetDescription(const WIN32_FIND_DATAW& file)
	{
		static std::map<std::wstring, std::pair<FILETIME, PluginDescription>> known;
		const auto [entry, isNew] = known.try_emplace(file.cFileName);
		auto& [time, description] = entry->second;
		if (isNew || CompareFileTime(&time, &file.ftLastWriteTime) != 0)
		{
			time = file.ftLastWriteTime;
			description = PluginManager::ReadDescription(std::filesystem::path(L"./plugins") / file.cFileName);
		}
		return description;
	}

	/**
	 * @brief Finds all plugins in the folder, also those that are not loaded.
	 * @return The plugins.
	 */
	static std::vector<PluginView> GetPlugins()
	{
		std::vector<PluginView> plugins;
		WIN32_FIND_DATAW file;
		HANDLE search = FindFirstFileW(L"./plugins/*.dll", &file);
		if (search == INVALID_HANDLE_VALUE)
			return plugins;

		do
		{
			PluginView view {std::filesystem::path(file.cFileName).stem().wstring()};
			view.IsLoadedOnStart = PluginManager::IsLoadedOnStart(view.file);
			const auto plugin = PluginManager::Get()->Find(view.file);
			const PluginDescription& description = plugin ? *plugin : GetDescription(file);
			view.name = description.name;
			view.shortName = description.shortName;
			view.description = description.description;
			if (plugin)
			{
				view.isLoaded = true;
				view.mayUnload = plugin->mayUnload;
			}
			plugins.push_back(view);
		} while (FindNextFileW(search, &file));
		FindClose(search);
		return plugins;
	}

	static std::shared_ptr<const GameLists> gameLists;

	/** @brief Reads the names of everything in the game that can be chosen in the window. */
	void ReadGameLists()
	{
		gameLists = GameLists::Read();
	}

	/** @brief Copies everything that the window shows about the server. */
	std::shared_ptr<const Snapshot> TakeSnapshot()
	{
		// It is only taken again if plugins were loaded or unloaded since the last time
		static std::shared_ptr<const Catalog> catalog;
		static uint catalogVersion = 0;
		if (const auto version = PluginManager::Get()->GetVersion(); !catalog || catalogVersion != version)
		{
			catalog = TakeCatalog();
			catalogVersion = version;
		}

		const auto* globals = CoreGlobals::GetConst();

		auto snapshot = std::make_shared<Snapshot>();
		snapshot->loadInMs = globals->serverLoadInMs;
		snapshot->playerCount = globals->playerCount;
		snapshot->maxPlayers = Players.GetMaxPlayerCount();
		snapshot->npcsDisabled = globals->disableNpcs;
		snapshot->isWatched = Heartbeat::IsWatched();
		snapshot->uptimeInSeconds = Hk::Time::GetUptimeInSeconds();
		snapshot->secondsUntilShutdown = ShutdownTimer::GetSecondsLeft();
		if (const auto seconds = ShutdownTimer::GetSecondsUntilRestart())
			snapshot->nextRestart = ShutdownTimer::DescribeTime(*seconds);
		snapshot->catalog = catalog;
		snapshot->gameLists = gameLists;
		snapshot->accountsPath = globals->accountsPath;
		snapshot->plugins = GetPlugins();
		for (const auto& player : Hk::Admin::GetPlayers())
		{
			snapshot->players.emplace_back(player.client, player.character, player.system, player.base, player.ip, player.connectionInfo.dwRoundTripLatencyMS);
		}
		return snapshot;
	}
} // namespace Window
