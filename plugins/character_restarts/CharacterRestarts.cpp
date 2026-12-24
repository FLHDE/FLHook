#include "CharacterRestarts.h"

namespace Plugins::CharacterRestarts
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Finds the character file that a restart uses.
	 * @param name The name of the restart.
	 * @return The path.
	 */
	static std::string GetRestartFile(const std::wstring& name)
	{
		return std::format("config\\restarts\\{}.fl", wstos(name));
	}

	/**
	 * @brief Lists the restarts.
	 * @param client The player.
	 */
	static void ShowRestarts(ClientId client)
	{
		std::vector<std::wstring> lines;
		for (const auto& [name, cost] : global->config.restarts)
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

	/**
	 * @brief Checks whether the player may use a restart, and tells them if not.
	 * @param client The player.
	 * @param cost The price in credits.
	 * @return True if that is the case.
	 */
	static bool MayRestart(ClientId client, uint cost)
	{
		if (Hk::Player::GetCurrentBase(client).has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return false;
		}

		const auto& config = global->config;
		if (config.maximumRank != 0 && Hk::Player::GetRank(client).value_or(INT_MAX) > static_cast<int>(config.maximumRank))
		{
			PrintUserCmdText(client, L"Your level is too high. Create a new character to use a restart.");
			return false;
		}

		if (config.maximumCash != 0 && Hk::Player::GetCash(client).value_or(0) > config.maximumCash)
		{
			PrintUserCmdText(client, L"You have too many credits. Create a new character to use a restart.");
			return false;
		}

		return Hk::Player::CanPay(client, cost);
	}

	/**
	 * @brief Overwrites a character with the one of the restart. The name and the description stay.
	 * @param file The character file.
	 * @param restartFile The file of the restart.
	 * @param name The name of the character.
	 * @param cash The number of credits.
	 */
	static void ReplaceCharacter(const std::string& file, const std::string& restartFile, const std::wstring& name, uint cash)
	{
		const std::string description = IniGetS(file, "Player", "description", "");
		const std::string timeStamp = IniGetS(file, "Player", "tstamp", "0");
		if (!::CopyFileA(restartFile.c_str(), file.c_str(), FALSE))
			throw std::runtime_error("copy template");

		FlcDecodeFile(file.c_str(), file.c_str()); // The template may be encrypted as well
		IniWriteW(file, "Player", "name", name);
		IniWrite(file, "Player", "description", description);
		IniWrite(file, "Player", "tstamp", timeStamp);
		IniWrite(file, "Player", "money", std::to_string(cash));
	}

	/**
	 * @brief The command /restart: without a name it lists the restarts.
	 * @param client The player.
	 * @param name The name of the restart.
	 */
	void UserCmd_Restart(ClientId client, const std::optional<std::wstring>& name)
	{
		if (!name)
		{
			ShowRestarts(client);
			return;
		}

		const auto restart = std::ranges::find_if(global->config.restarts, [&](const auto& item) { return ToLower(item.first) == ToLower(*name); });
		if (restart == global->config.restarts.end())
		{
			PrintUserCmdText(client, std::format(L"There is no restart {}. Type /restart to see them all.", *name));
			return;
		}

		const uint cost = restart->second;
		const std::string restartFile = GetRestartFile(restart->first);
		if (!std::filesystem::exists(restartFile))
		{
			PrintUserCmdText(client, L"This restart does not work. Please tell an admin.");
			AddLog(LogType::Normal, LogLevel::Err, std::format("The character file of a restart is missing: {}", restartFile));
			return;
		}

		// If the server finds something wrong with a player when it saves the character, it kicks them
		Hk::Player::SaveChar(client);
		if (!Hk::Client::IsValidClientID(client))
			return;

		if (!MayRestart(client, cost))
			return;

		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
		const uint newCash = Hk::Player::GetCash(client).value() - cost;
		const std::string file = Hk::Client::GetCharFilePath(Players.FindAccountFromClientID(client), characterName);
		global->offlineChanges.Add(std::format("User restart {} for {}", restartFile, wstos(characterName)),
		    {characterName},
		    L"Updating character, please wait 10 seconds before reconnecting",
		    [characterName, restartFile, newCash, file] {
			    OfflineChanges::EditCharFile(file, [&] { ReplaceCharacter(file, restartFile, characterName, newCash); });
		    });
	}

	const std::vector<Timer> timers = {{[] { global->offlineChanges.Process(); }, 1}};

	const std::vector commands = {
	    PlayerCommand(L"/restart", L"[name]", UserCmd_Restart,
	        L"Lets this character start over, for example with another ship. You lose everything that it has! Without a name, it lists what you can choose."),
	};
} // namespace Plugins::CharacterRestarts

using namespace Plugins::CharacterRestarts;

REFL_AUTO(type(Config), field(maximumCash, AttrHelp("Characters with more credits than this can't be restarted. 0 switches it off.")),
    field(maximumRank, AttrHelp("Characters with a higher rank than this can't be restarted. 0 switches it off.")),
    field(restarts, AttrColumns("Restart", "Cost"),
        AttrHelp("The restarts that players can choose with /restart, and what each costs. Each needs a character file with its name in the folder "
                 "config\\restarts, for example example.fl.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Character Restarts");
	pi->shortName("character_restarts");
	pi->description(
	    "Players can start again with another ship, place and reputation. Each restart is a character file that you put into the folder config/restarts.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
