#include "Arena.h"

namespace Plugins::Arena
{
	const auto global = std::make_unique<Global>();

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->transferFlags[client] = ClientState::None;
	}

	void UserCmd_Conn(ClientId client);
	void UserCmd_Return(ClientId client);
	std::vector commands = {
	    PlayerCommand(L"/arena", L"", UserCmd_Conn, L"Takes you to the arena when you undock."),
	    PlayerCommand(L"/return", L"", UserCmd_Return, L"Takes you back to the base you came from when you undock. Only works in the arena."),
	};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->base = CreateID(global->config.base.c_str());
		global->blockedSystems = CreateIDs(global->config.blockedSystems);

		// The server owner can choose the name of the first command.
		commands[0].names = {L"/" + ToLower(stows(global->config.command))};
	}

	/**
	 * @brief Checks whether a player is docked at a base.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	bool IsDockedClient(unsigned int client)
	{
		return Hk::Player::GetCurrentBase(client).has_value();
	}

	/**
	 * @brief Checks whether the cargo hold is empty, so that nobody uses the arena to trade without danger.
	 * @param client The player.
	 * @return True if it is empty.
	 */
	bool ValidateCargo(ClientId client)
	{
		if (const auto playerName = Hk::Client::GetCharacterNameByID(client); playerName.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(playerName.error()));
			return false;
		}
		int holdSize = 0;

		const auto cargo = Hk::Player::EnumCargo(client, holdSize);
		if (cargo.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cargo.error()));
			return false;
		}

		for (const auto& item : cargo.value())
		{
			bool flag = false;
			pub::IsCommodity(item.iArchId, flag);

			if (flag)
				return false;
		}

		return true;
	}

	/**
	 * @brief Saves in the character file where the player has to return to.
	 * @param client The player.
	 */
	void StoreReturnPointForClient(unsigned int client)
	{
		auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
			return;

		Hk::Ini::SetCharacterIni(client, L"conn.retbase", std::to_wstring(base.value()));
	}

	/**
	 * @brief Finds out where the player has to return to.
	 * @param client The player.
	 * @return The base, or 0 if they did not come here with the command.
	 */
	unsigned int ReadReturnPointForClient(unsigned int client)
	{
		return Hk::Ini::GetCharacterIniUint(client, L"conn.retbase");
	}

	/**
	 * @brief Moves a player to a base, and tells them if it does not work.
	 * @param client The player.
	 * @param targetBase The base.
	 * @return True if it has worked.
	 */
	bool MoveClient(unsigned int client, unsigned int targetBase)
	{
		const auto result = Hk::Player::Beam(client, targetBase);
		if (result.has_error())
			PrintUserCmdText(client, Hk::Err::ErrGetText(result.error()));
		return result.has_value();
	}

	/**
	 * @brief Checks whether a player is docked at a certain base.
	 * @param client The player.
	 * @param target The base.
	 * @return True if that is the case.
	 */
	bool CheckReturnDock(unsigned int client, unsigned int target)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.value() == target)
			return true;

		return false;
	}

	/**
	 * @brief A player who has just selected a character does not go anywhere.
	 * @param charFilename The character file.
	 * @param client The player.
	 */
	void CharacterSelect([[maybe_unused]] const std::string& charFilename, ClientId& client)
	{
		global->transferFlags[client] = ClientState::None;
	}

	/**
	 * @brief Moves a player who undocks to the arena or back, if they have typed one of the commands.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch_AFTER([[maybe_unused]] const uint& ship, ClientId& client)
	{
		if (global->transferFlags[client] == ClientState::Transfer)
		{
			if (!ValidateCargo(client))
			{
				PrintUserCmdText(client, StrInfo2);
				return;
			}

			global->transferFlags[client] = ClientState::None;
			MoveClient(client, global->base);
			return;
		}

		if (global->transferFlags[client] == ClientState::Return)
		{
			if (!ValidateCargo(client))
			{
				PrintUserCmdText(client, StrInfo2);
				return;
			}

			global->transferFlags[client] = ClientState::None;
			const unsigned int returnPoint = ReadReturnPointForClient(client);

			if (!returnPoint)
				return;

			if (MoveClient(client, returnPoint))
				Hk::Ini::SetCharacterIni(client, L"conn.retbase", L"0");
			return;
		}
	}

	/**
	 * @brief The command that brings the player to the arena when they undock. Its name is in the settings.
	 * @param client The player.
	 */
	void UserCmd_Conn(ClientId client)
	{
		const auto* arena = Universe::get_base(global->base);
		if (!arena)
		{
			PrintUserCmdText(client, L"The arena is not available.");
			AddLog(LogType::Normal, LogLevel::Err, std::format("The base of the arena does not exist: {}", global->config.base));
			return;
		}

		// Not in the arena itself, and not in a blocked system
		const SystemId system = Hk::Player::GetSystem(client).value();
		if (system == arena->systemId || std::ranges::find(global->blockedSystems, system) != global->blockedSystems.end())
		{
			PrintUserCmdText(client, L"You can't go to the arena from this system.");
			return;
		}

		if (!IsDockedClient(client))
		{
			PrintUserCmdText(client, StrInfo1);
			return;
		}

		if (!ValidateCargo(client))
		{
			PrintUserCmdText(client, StrInfo2);
			return;
		}

		StoreReturnPointForClient(client);
		PrintUserCmdText(client, L"You get to the arena when you undock.");
		global->transferFlags[client] = ClientState::Transfer;
	}

	/**
	 * @brief The command /return: brings the player back when they undock.
	 * @param client The player.
	 */
	void UserCmd_Return(ClientId client)
	{
		if (!ReadReturnPointForClient(client))
		{
			PrintUserCmdText(client, L"You did not come here with /arena.");
			return;
		}

		if (!IsDockedClient(client))
		{
			PrintUserCmdText(client, StrInfo1);
			return;
		}

		if (!CheckReturnDock(client, global->base))
		{
			PrintUserCmdText(client, L"You have to be docked at the arena.");
			return;
		}

		if (!ValidateCargo(client))
		{
			PrintUserCmdText(client, StrInfo2);
			return;
		}

		PrintUserCmdText(client, L"You get back to where you were when you undock.");
		global->transferFlags[client] = ClientState::Return;
	}
} // namespace Plugins::Arena

using namespace Plugins::Arena;

REFL_AUTO(type(Config), field(command, AttrHelp("The command that brings players to the arena, without the slash.")),
    field(base, AttrPick(GameList::Bases), AttrHelp("Where the command brings players to: a base in the system for the fights.")),
    field(blockedSystems, AttrPick(GameList::Systems), AttrHelp("The command can't be used in these systems.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Arena");
	pi->shortName("arena");
	pi->description("Players on a base can go to an arena system to fight each other, and come back to the base afterwards.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
}
