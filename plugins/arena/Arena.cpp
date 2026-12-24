/**
 * @date August, 2022
 * @author MadHunter (Ported by Raikkonen 2022)
 * @defgroup Arena Arena
 * @brief
 * This plugin is used to beam players to/from an arena system for the purpose of pvp.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - arena (configurable) - This beams the player to the pvp system.
 * - return - This returns the player to their last docked base.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin uses the "Base" plugin.
 */

#include "Arena.h"

namespace Plugins::Arena
{
	const auto global = std::make_unique<Global>();

	/// Clear client info when a client connects.
	void ClearClientInfo(ClientId& client)
	{
		global->transferFlags[client] = ClientState::None;
	}

	// Client command processing
	void UserCmd_Conn(ClientId client);
	void UserCmd_Return(ClientId client);
	std::vector commands = {
	    PlayerCommand(L"/arena", L"", UserCmd_Conn, L"Sends you to the designated arena system."),
	    PlayerCommand(L"/return", L"", UserCmd_Return, L"Returns you to your last docked base."),
	};

	/// Load the configuration
	void LoadSettings()
	{
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());
		global->base = CreateID(global->config->base.c_str());
		global->blockedSystems.clear();
		for (const auto& system : global->config->blockedSystems)
			global->blockedSystems.push_back(CreateID(system.c_str()));

		// The server owner can choose the name of the first command.
		commands[0].names = {L"/" + ToLower(stows(global->config->command))};

		// global->baseCommunicator = static_cast<BaseCommunicator*>(PluginCommunicator::ImportPluginCommunicator(BaseCommunicator::pluginName));
	}

	/** @ingroup Arena
	 * @brief Returns true if the client is docked, returns false otherwise.
	 */
	bool IsDockedClient(unsigned int client)
	{
		return Hk::Player::GetCurrentBase(client).has_value();
	}

	/** @ingroup Arena
	 * @brief Returns true if the client doesn't hold any commodities, returns false otherwise. This is to prevent people using the arena system as a trade
	 * shortcut.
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

			// Some commodity present.
			if (flag)
				return false;
		}

		return true;
	}

	/** @ingroup Arena
	 * @brief Stores the return point for the client in their save file (this should be changed).
	 */
	void StoreReturnPointForClient(unsigned int client)
	{
		// It's not docked at a custom base, check for a regular base
		auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
			return;

		Hk::Ini::SetCharacterIni(client, L"conn.retbase", std::to_wstring(base.value()));
	}

	/** @ingroup Arena
	 * @brief This returns the return base id that is stored in the client's save file.
	 */
	unsigned int ReadReturnPointForClient(unsigned int client)
	{
		return Hk::Ini::GetCharacterIniUint(client, L"conn.retbase");
	}

	/** @ingroup Arena
	 * @brief Move the specified client to the specified base.
	 */
	void MoveClient(unsigned int client, unsigned int targetBase)
	{
		// Ask that another plugin handle the beam.
		// if (global->baseCommunicator && global->baseCommunicator->CustomBaseBeam(client, targetBase))
		//	return;

		// No plugin handled it, do it ourselves.
		Hk::Player::Beam(client, targetBase);
	}

	/** @ingroup Arena
	 * @brief Checks the client is in the specified base. Returns true is so, returns false otherwise.
	 */
	bool CheckReturnDock(unsigned int client, unsigned int target)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.value() == target)
			return true;

		return false;
	}

	/** @ingroup Arena
	 * @brief Hook on CharacterSelect. Sets their transfer flag to "None".
	 */
	void CharacterSelect([[maybe_unused]] const std::string& charFilename, ClientId& client)
	{
		global->transferFlags[client] = ClientState::None;
	}

	/** @ingroup Arena
	 * @brief Hook on PlayerLaunch. If their transfer flags are set appropriately, redirect the undock to either the arena base or the return point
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

			MoveClient(client, returnPoint);
			Hk::Ini::SetCharacterIni(client, L"conn.retbase", L"0");
			return;
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// USER COMMANDS
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @ingroup Arena
	 * @brief Used to switch to the arena system
	 */
	void UserCmd_Conn(ClientId client)
	{
		const auto* arena = Universe::get_base(global->base);
		if (!arena)
		{
			PrintUserCmdText(client, L"The arena is not available.");
			AddLog(LogType::Normal, LogLevel::Err, std::format("The base of the arena does not exist: {}", global->config->base));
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

	/** @ingroup Arena
	 * @brief Used to return from the arena system.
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

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Arena");
	pi->shortName("arena");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
}
