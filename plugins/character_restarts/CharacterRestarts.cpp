/**
 * @date Feb 2010
 * @author Cannon, ported by Raikkonen and Nen
 * @defgroup CharacterRestarts Character Restarts
 * @brief
 * The plugin allows the players to apply a predefined template onto their character (ship, location, reps).
 * Available restarts are stored as .fl files and should be located in EXE/config/restarts
 *
 * @paragraph cmds Player Commands
 * -restart [name] - applies the chosen template onto this character, or lists the available ones
 *
 * @paragraph adminCmds Admin Commands
 * None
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

	/// The character file that a restart uses
	static std::string GetRestartFile(const std::wstring& name)
	{
		return std::format("config\\restarts\\{}.fl", wstos(name));
	}

	/* User Commands */

	static void ShowRestarts(ClientId client)
	{
		std::vector<std::wstring> lines;
		for (const auto& [name, cost] : global->config->restarts)
		{
			if (std::filesystem::exists(GetRestartFile(name)))
				lines.push_back(cost ? std::format(L"{} - {} credits", name, ToMoneyStr(cost)) : name);
		}

		if (lines.empty())
		{
			PrintUserCmdText(client, L"There are no restarts on this server.");
			return;
		}

		PrintUserCmdText(client, L"You can start over with one of these:");
		for (const auto& line : lines)
			PrintUserCmdText(client, line);
		PrintUserCmdText(client, L"Type /restart and a name. You lose everything that this character has.");
	}

	void UserCmd_Restart(ClientId client, const std::optional<std::wstring>& name)
	{
		if (!name)
		{
			ShowRestarts(client);
			return;
		}

		// Get the character name for this connection.
		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

		const auto restart = global->config->restarts.find(*name);
		if (restart == global->config->restarts.end())
		{
			PrintUserCmdText(client, std::format(L"There is no restart {}. Type /restart to see them all.", *name));
			return;
		}

		const uint cost = restart->second;
		const std::string restartFile = GetRestartFile(*name);
		if (!std::filesystem::exists(restartFile))
		{
			PrintUserCmdText(client, L"This restart does not work. Please tell an admin.");
			AddLog(LogType::Normal, LogLevel::Err, std::format("The character file of a restart is missing: {}", restartFile));
			return;
		}

		// Saving the characters forces an anti-cheat checks and fixes
		// up a multitude of other problems.
		Hk::Player::SaveChar(client);
		if (!Hk::Client::IsValidClientID(client))
			return;

		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		if (global->config->maximumRank != 0)
		{
			const auto rank = Hk::Player::GetRank(characterName);
			if (rank.has_error() || rank.value() > global->config->maximumRank)
			{
				PrintUserCmdText(client, L"Your level is too high. Create a new character to use a restart.");
				return;
			}
		}

		const auto cash = Hk::Player::GetCash(characterName);
		if (cash.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
			return;
		}

		if (global->config->maximumCash != 0 && cash > global->config->maximumCash)
		{
			PrintUserCmdText(client, L"You have too many credits. Create a new character to use a restart.");
			return;
		}

		if (cash.value() < cost)
		{
			PrintUserCmdText(client, std::format(L"You need {} more credits for this restart.", ToMoneyStr(cost - cash.value())));
			return;
		}
		const uint newCash = cash.value() - cost;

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
	    PlayerCommand(L"/restart", L"[name]", UserCmd_Restart,
	        L"Lets this character start over, for example with another ship. You lose everything that it has! Without a name, it lists what you can choose."),
	};
} // namespace Plugins::CharacterRestarts
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::CharacterRestarts;

REFL_AUTO(type(Config), field(maximumCash, AttrHelp("Characters with more credits than this can't be restarted. 0 switches it off.")),
    field(maximumRank, AttrHelp("Characters with a higher rank than this can't be restarted. 0 switches it off.")),
    field(restarts, AttrColumns("Restart", "Cost"),
        AttrHelp("The restarts that players can choose with /restart, and what each costs. Each needs a character file with its name in the folder "
                 "config\\restarts, for example example.fl.")));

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
