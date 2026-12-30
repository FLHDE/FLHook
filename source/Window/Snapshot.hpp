#pragma once
#include "Global.hpp"
#include "Data/GameLists.hpp"
#include "Window/Window.hpp"

namespace Window
{
	/** @brief A player, as the window shows them. */
	struct PlayerView
	{
		uint client = 0;
		std::wstring name;
		std::wstring system; // the nickname
		std::wstring base;   // the nickname, or empty if the player is in space
		std::wstring ip;
		uint ping = 0;
	};

	/** @brief A plugin, as the window shows it. */
	struct PluginView
	{
		std::wstring file; // without ".dll"
		std::string name;  // empty if this is no plugin for this version of FLHook, like the next two
		std::string shortName;
		std::string description;
		bool isLoaded = false;
		bool IsLoadedOnStart = false;
		bool mayUnload = true;
	};

	/** @brief An argument of a command. */
	struct ArgumentView
	{
		std::wstring name;
		ArgumentInfo info;
	};

	/** @brief An admin command. */
	struct CommandView
	{
		std::string owner; // FLHook or the name of a plugin
		std::wstring name;
		std::wstring description;
		std::vector<ArgumentView> arguments;
		bool canBeUndone = true;
	};

	/** @brief A file with settings. */
	struct SettingsView
	{
		std::string owner;  // FLHook or the name of a plugin
		std::string plugin; // its short name, or empty for FLHook
		std::string file;
		SettingInfo info;
	};

	/** @brief What only changes if plugins are loaded or unloaded. */
	struct Catalog
	{
		std::vector<CommandView> commands;
		std::vector<GameListItem> playerCommands;
		std::vector<std::shared_ptr<const SettingsView>> settings;
	};

	/** @brief A copy of what the window shows about the server. */
	struct Snapshot
	{
		uint loadInMs = 0;
		uint playerCount = 0;
		uint maxPlayers = 0;
		bool npcsDisabled = false;
		bool isWatched = true; // by FLWatcher
		uint uptimeInSeconds = 0;
		std::optional<uint> secondsUntilShutdown;
		std::wstring nextRestart; // how long it is until the next daily restart, or empty if there are none
		std::vector<PlayerView> players;
		std::vector<PluginView> plugins; // all in the folder, also those that are not loaded
		std::shared_ptr<const Catalog> catalog;
		std::shared_ptr<const GameLists> gameLists;
		std::string accountsPath; // the folder with the accounts

		/**
		 * @brief Finds an admin command.
		 * @param name The name of the command.
		 * @return The command, or null if there is no such command.
		 */
		const CommandView* FindCommand(const std::wstring& name) const;

		/**
		 * @brief Finds the things of one kind.
		 * @param list Which kind.
		 * @return The list, which is empty if it could not be read.
		 */
		const std::vector<GameListItem>& GetList(GameList list) const;

		/**
		 * @brief Finds something of the game.
		 * @param list The list of the game that it is from.
		 * @param nickname The nickname.
		 * @return The entry, or null if there is none.
		 */
		const GameListItem* Find(GameList list, const std::wstring& nickname) const;

		/**
		 * @brief Finds something of the game.
		 * @param list The list of the game that it is from.
		 * @param id The ID.
		 * @return The entry, or null if there is none.
		 */
		const GameListItem* Find(GameList list, uint id) const;

		/**
		 * @brief Finds the name that players see.
		 * @param list The list of the game that it is from.
		 * @param nickname The nickname.
		 * @return The name, or the nickname if it has none.
		 */
		std::wstring GetName(GameList list, const std::wstring& nickname) const;

		/**
		 * @brief Finds the name that players see.
		 * @param list The list of the game that it is from.
		 * @param id The ID.
		 * @return The name, or the nickname if it has none, or the ID if the game doesn't have it.
		 */
		std::wstring GetName(GameList list, uint id) const;
	};

	/**
	 * @brief Copies everything that the window shows about the server. Only for the thread of the game.
	 * @return The copy.
	 */
	std::shared_ptr<const Snapshot> TakeSnapshot();
} // namespace Window
