#pragma once
#include "Global.hpp"
#include "Window/Window.hpp"

namespace Window
{
	struct PlayerView
	{
		uint client = 0;
		std::wstring name;
		std::wstring system; // the nickname
		std::wstring base;   // the nickname, or empty if the player is in space
		std::wstring ip;
		uint ping = 0;
	};

	struct PluginView
	{
		std::wstring file; // without ".dll"
		std::string name;  // only known if it is loaded
		std::string shortName;
		bool isLoaded = false;
		bool isLoadedOnStart = false;
		bool mayUnload = true;
	};

	struct ArgumentView
	{
		std::wstring name;
		ArgumentInfo info;
	};

	struct CommandView
	{
		std::string owner; // FLHook or the name of a plugin
		std::wstring name;
		std::wstring description;
		std::vector<ArgumentView> arguments;
		bool needsConfirmation = false;
	};

	struct NicknameView
	{
		std::string nickname;
		std::wstring name; // what players see, if it has a name
	};

	//! What only changes if plugins are loaded or unloaded
	struct Catalog
	{
		std::vector<CommandView> commands;
	};

	//! A copy of what the window shows about the server
	struct Snapshot
	{
		uint loadInMs = 0;
		uint playerCount = 0;
		uint maxPlayers = 0;
		bool npcsDisabled = false;
		uint uptimeInSeconds = 0;
		std::optional<uint> secondsUntilShutdown;
		std::vector<PlayerView> players;
		std::vector<PluginView> plugins; // all in the folder, also those that are not loaded
		std::shared_ptr<const Catalog> catalog;

		//! Returns nothing if there is no such command.
		const CommandView* FindCommand(const std::wstring& name) const;
		const std::vector<NicknameView>& GetList(GameList list) const;
		//! Returns the name with the nickname, or only the nickname if it has no name.
		std::wstring GetName(GameList list, const std::wstring& nickname) const;
	};

	//! Only for the thread of the game
	std::shared_ptr<const Snapshot> TakeSnapshot();
} // namespace Window
