/**
 * @date Feb 2010
 * @author Cannon, ported by Raikkonen
 * @defgroup Rename Rename
 * @brief
 * The plugin allows players to rename their characters, move them between accounts and
 * create password-protected player tags.
 *
 * @paragraph cmds Player Commands
 * tag create <tag> <master password> <description> - registers a tag and creates master password used to manage password used for renames using the tag
 * tag delete <tag> <master password> - deregisters the player tag
 * tag password <tag> <master password> <rename password> - sets the password used to apply the tag
 * rename <name> [password] - renames the character to the specified name, requires password if includes a protected tag
 * movecode <code> - registers a move code for this character
 * movechar <name> <code> - moves the selected character onto the account of currently logged-in character.
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - setaccmovecode <charname> <code> - sets the move code of all characters on the account of this character, "none" clears it
 * - showtags - lists all tags with their passwords
 * - addtag <tag> <master password> <description> - registers a tag
 * - droptag <tag> - deregisters a tag
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "Rename.h"

namespace Plugins::Rename
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		LoadTags();
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());
	}

	//! Stops the character from being created, and sends the list of characters again so that the client does not wait for the new one.
	static void RefuseNewCharacter(ClientId client)
	{
		global->returnCode = ReturnCode::SkipAll;
		Server.CharacterInfoReq(client, true);
	}

	void CreateNewCharacter(SCreateCharacterInfo const& si, ClientId& client)
	{
		// If this ship name starts with a restricted tag then the ship may only be created using rename and the faction password
		const std::wstring charName(si.wszCharname);
		const auto tag = global->tagList.FindTagOfCharacter(charName);
		const bool isProtected = tag != global->tagList.tags.end() && !tag->renamePassword.empty();
		const bool hasOtherLetters = std::ranges::any_of(charName, [](wchar_t ch) { return ch > 0x7F; });
		if (isProtected || (global->config->asciiNamesOnly && hasOtherLetters))
			RefuseNewCharacter(client);
	}

	void DeleteCharacter(const std::string& charFilename, ClientId& client)
	{
		const std::string folder = Hk::Client::GetAccountFolder(Hk::Client::GetAccountByClientID(client));
		if (std::filesystem::exists(folder + "rename.ini"))
			IniDelete(folder + "rename.ini", "General", wstos(IniGetWS(folder + charFilename, "Player", "Name", L"")));
	}

	// Remember when a tag was last used
	void CharacterSelect_AFTER([[maybe_unused]] const std::string& charFilename, ClientId& client)
	{
		const auto charName = Hk::Client::GetCharacterNameByID(client);
		if (const auto& tag = global->tagList.FindTagOfCharacter(charName.value()); tag != global->tagList.tags.end() && !tag->renamePassword.empty())
		{
			tag->lastAccess = Hk::Time::GetUnixSeconds();
		}
	}

	void ThrowIfFailed(const cpp::result<void, Error>& result)
	{
		if (result.has_error())
			throw std::runtime_error(wstos(Hk::Err::ErrGetText(result.error())));
	}

	/// Renames a character that is offline.
	void RenameCharacter(const std::wstring& charName, const std::wstring& newCharName)
	{
		ThrowIfFailed(Hk::Player::Rename(charName, newCharName, false));

		// Update any mail references this character had before
		MailManager::i()->UpdateCharacterName(wstos(charName), wstos(newCharName));
	}

	/// Returns an empty text if a character can get the name.
	static std::wstring GetProblemWithName(const std::wstring& name, const std::optional<std::wstring>& password)
	{
		if (Hk::Client::GetAccountByCharName(name).has_value())
			return Hk::Err::ErrGetText(Error::AlreadyExists);

		if (name.length() > 23)
			return Hk::Err::ErrGetText(Error::CharacterNameTooLong);

		if (name.length() < MinCharacterNameLength)
			return std::format(L"The name has to have at least {} characters.", MinCharacterNameLength);

		const auto& tags = global->tagList.tags;
		const auto owned = std::ranges::find_if(tags, [&name](const auto& tag) { return name.starts_with(tag.tag) && !tag.renamePassword.empty(); });
		if (owned == tags.end())
			return password ? L"This name has no protected tag, so it needs no password. Names can't have spaces." : L"";

		if (!password)
			return std::format(L"The tag {} is protected. Type its password after the name.", owned->tag);

		if (*password != owned->masterPassword && *password != owned->renamePassword)
			return std::format(L"This is not the password of the tag {}.", owned->tag);

		return L"";
	}

	void UserCmd_Rename(ClientId client, const std::wstring& newCharName, const std::optional<std::wstring>& password)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		if (const auto problem = GetProblemWithName(newCharName, password); !problem.empty())
		{
			PrintUserCmdText(client, problem);
			return;
		}

		// Get the character name for this connection.
		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		// Saving the characters forces an anti-cheat checks and fixes
		// up a multitude of other problems.
		Hk::Player::SaveChar(charname);
		if (!Hk::Client::IsValidClientID(client))
			return;

		// Read the current number of credits for the player
		// and check that the character has enough cash.
		const auto cash = Hk::Player::GetCash(charname);
		if (cash.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
			return;
		}
		if (global->config->renameCost > 0 && cash < global->config->renameCost)
		{
			PrintUserCmdText(client, std::format(L"You need {} credits for this.", ToMoneyStr(global->config->renameCost)));
			return;
		}

		// Read the last time a rename was done on this character
		const std::string renameFile = Hk::Client::GetAccountFolder(Hk::Client::GetAccountByClientID(client)) + "rename.ini";

		// If a rename was done recently by this player then reject the request.
		// I know that time() returns time_t...shouldn't matter for a few years
		// yet.
		if (uint lastRenameTime = IniGetI(renameFile, "General", wstos(charname), 0);
		    (lastRenameTime + 300) < Hk::Time::GetUnixSeconds() && (lastRenameTime + global->config->renameWaitTime) > Hk::Time::GetUnixSeconds())
		{
			PrintUserCmdText(client, L"You have renamed this character too recently.");
			return;
		}

		// Remove cash if we're charging for it.
		if (global->config->renameCost > 0)
			Hk::Player::RemoveCash(charname, global->config->renameCost);

		IniWrite(renameFile, "General", wstos(newCharName), std::to_string(Hk::Time::GetUnixSeconds()));
		global->offlineChanges.Add(wstos(std::format(L"User rename {} to {} ({})", charname, newCharName, Hk::Client::GetAccountIdByClientID(client))),
		    {charname},
		    L"Updating character, please wait 10 seconds before reconnecting",
		    [charname, newCharName] { RenameCharacter(charname, newCharName); });
	}

	const std::vector<Timer> timers = {{[] { global->offlineChanges.Process(); }, 5}};

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/tag create", L"<tag> <master password> <description>", UserCmd_MakeTag,
	        L"Makes a tag yours, for example [LN], so that others can't start their names with it. You need the master password to change it later."),
	    PlayerCommand(L"/tag password", L"<tag> <master password> <new password>", UserCmd_SetTagPass,
	        L"Sets the password for the members. They type it after the new name in /rename to use the tag."),
	    PlayerCommand(L"/tag delete", L"<tag> <master password>", UserCmd_DropTag, L"Gives a tag free again."),
	    PlayerCommand(
	        L"/rename", L"<new name> [password]", UserCmd_Rename, L"Renames your character. A name with a protected tag needs the password of the tag."),
	    PlayerCommand(L"/movechar", L"<name> <code>", UserCmd_MoveChar, L"Moves a character from another account to this one."),
	    PlayerCommand(L"/movecode", L"<code>", UserCmd_SetMoveCharCode,
	        L"Sets the code that is needed to move this character to another account. The code \"none\" stops anyone from moving it."),
	};

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"setaccmovecode", L"<player> <code>", AdminCmd_SetAccMoveCode,
	        L"Sets the code with which a character can be moved to another account."),
	    AdminCommand(RIGHT_SUPERADMIN, L"showtags", L"", AdminCmd_ShowTags, L"Lists the tags that are reserved for clans."),
	    AdminCommand(RIGHT_SUPERADMIN, L"addtag", L"<tag> <master password> <description>", AdminCmd_AddTag, L"Reserves a tag for a clan."),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"droptag", L"<tag>", AdminCmd_DropTag, L"Gives a reserved tag free again.")),
	};
} // namespace Plugins::Rename

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::Rename;
REFL_AUTO(type(Config), field(renameCost, AttrHelp("What it costs to rename a character, in credits.")),
    field(renameWaitTime, AttrHelp("How long players have to wait until they can rename a character again, in seconds. For example 86400 for a day.")),
    field(moveCost, AttrHelp("What it costs to move a character, in credits.")),
    field(tagCost, AttrHelp("What it costs to protect the tag of a clan with /tag create, in credits. Only players who know its password can use it then.")),
    field(asciiNamesOnly, AttrHelp("Only allows letters without accents, digits and the usual signs in names.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Rename");
	pi->shortName("rename");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CreateNewCharacter, &CreateNewCharacter);
	pi->emplaceHook(HookedCall::IServerImpl__DestroyCharacter, &DeleteCharacter);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
