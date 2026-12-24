/**
 * @date Feb 2010
 * @author Cannon, ported by Raikkonen and Nen
 * @defgroup CharacterRestarts Character Restarts
 * @brief
 * The plugin allows the players to apply a predefined template onto their character (ship, location, reps).
 * Available restarts are stored as .fl files and should be located in EXE/config/restarts
 *
 * @paragraph cmds Player Commands
 * -showrestarts - lists available templates
 * -restart <restartName> - applies the chosen template onto this character
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "availableRestarts": {"zoner": 0},
 *     "enableRestartCost": false,
 *     "maxCash": 1000000,
 *     "maxRank": 5
 * }
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "CharacterRestarts.h"

namespace Plugins::CharacterRestarts
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();

		global->config = std::make_unique<Config>(config);
	}

	/* User Commands */

	void UserCmd_ShowRestarts(ClientId client)
	{
		if (global->config->availableRestarts.empty())
		{
			PrintUserCmdText(client, L"There are no restarts available.");
			return;
		}

		PrintUserCmdText(client, L"You can use these restarts:");
		for (const auto& [key, value] : global->config->availableRestarts)
		{
			if (global->config->enableRestartCost)
			{
				PrintUserCmdText(client, std::format(L"{} - ${}", key, value));
			}
			else
			{
				PrintUserCmdText(client, key);
			}
		}
	}

	void UserCmd_Restart(ClientId client, const std::wstring& restartTemplate)
	{
		// Get the character name for this connection.
		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
		std::string restartFile;

		// Searching restart
		std::filesystem::path directory = "config\\restarts";
		if (!std::filesystem::exists(directory))
		{
			PrintUserCmdText(client, L"There has been an error with the restarts plugin. Please contact an Administrator.");
			AddLog(LogType::Normal, LogLevel::Err, "Missing restarts folder in config folder.");
			return;
		}

		for (const auto& entity : std::filesystem::directory_iterator(directory))
		{
			if (entity.is_directory() || entity.path().extension().string() != ".fl")
			{
				continue;
			}
			if (entity.path().filename().string() == wstos(restartTemplate + L".fl"))
			{
				restartFile = entity.path().string();
			}
		}
		if (restartFile.empty())
		{
			PrintUserCmdText(client, L"ERR Template does not exist");
			return;
		}

		// Saving the characters forces an anti-cheat checks and fixes
		// up a multitude of other problems.
		Hk::Player::SaveChar(client);
		if (!Hk::Client::IsValidClientID(client))
			return;

		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"ERR Not in base");
			return;
		}

		if (global->config->maxRank != 0)
		{
			const auto rank = Hk::Player::GetRank(characterName);
			if (rank.has_error() || rank.value() > global->config->maxRank)
			{
				PrintUserCmdText(client,
				    L"ERR You must create a new char to "
				    L"restart. Your rank is too high");
				return;
			}
		}

		const auto cash = Hk::Player::GetCash(characterName);
		if (cash.has_error())
		{
			PrintUserCmdText(client, L"ERR " + Hk::Err::ErrGetText(cash.error()));
			return;
		}

		if (global->config->maxCash != 0 && cash > global->config->maxCash)
		{
			PrintUserCmdText(client,
			    L"ERR You must create a new char to "
			    L"restart. Your cash is too high");
			return;
		}

		uint newCash = cash.value();
		if (global->config->enableRestartCost)
		{
			if (cash < global->config->availableRestarts[restartTemplate])
			{
				PrintUserCmdText(client,
				    L"You need $" + std::to_wstring(global->config->availableRestarts[restartTemplate] - cash.value()) + L" more credits to use this template");
				return;
			}
			newCash -= global->config->availableRestarts[restartTemplate];
		}

		const std::string file = Hk::Client::GetCharFilePath(Players.FindAccountFromClientID(client), characterName);
		global->offlineChanges.Add(std::format("User restart {} for {}", restartFile, wstos(characterName)),
		    {characterName},
		    L"Updating character, please wait 10 seconds before reconnecting",
		    [characterName, restartFile, newCash, file] {
			    OfflineChanges::EditCharFile(file, [&] {
				    const std::string description = IniGetS(file, "Player", "description", "");
				    const std::string timeStamp = IniGetS(file, "Player", "tstamp", "0");

				    // Overwrite the existing character file
				    if (!::CopyFileA(restartFile.c_str(), file.c_str(), FALSE))
					    throw std::runtime_error("copy template");

				    FlcDecodeFile(file.c_str(), file.c_str()); // The template may be encrypted as well
				    IniWriteW(file, "Player", "name", characterName);
				    IniWrite(file, "Player", "description", description);
				    IniWrite(file, "Player", "tstamp", timeStamp);
				    IniWrite(file, "Player", "money", std::to_string(newCash));
			    });
		    });
	}

	/* Hooks */
	const std::vector<Timer> timers = {{[] { global->offlineChanges.Process(); }, 1}};

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/restart", L"<name>", UserCmd_Restart, L"Restart with a template. This wipes your character!"),
	    PlayerCommand(L"/showrestarts", L"", UserCmd_ShowRestarts, L"Shows the available restarts on the server."),
	};
} // namespace Plugins::CharacterRestarts
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::CharacterRestarts;

REFL_AUTO(type(Config), field(maxCash, AttrHelp("Characters with more credits than this can't be restarted.")),
    field(maxRank, AttrHelp("Characters with a higher rank than this can't be restarted.")),
    field(enableRestartCost, AttrHelp("Whether restarts cost credits.")),
    field(availableRestarts,
        AttrHelp("The restarts that players can choose, and what each costs. The name is that of its character file in the restarts folder.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Character Restarts");
	pi->shortName("character_restarts");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
