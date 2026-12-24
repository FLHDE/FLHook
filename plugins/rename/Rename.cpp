#include "Rename.h"

namespace Plugins::Rename
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings and the tags. */
	void LoadSettings()
	{
		LoadTags();
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Stops a character from being created, and sends the list of characters again so that the client does not wait for the new one.
	 * @param client The player.
	 */
	static void RefuseNewCharacter(ClientId client)
	{
		global->returnCode = ReturnCode::SkipAll;
		Server.CharacterInfoReq(client, true);
	}

	/**
	 * @brief Called when a player creates a character. Refuses names with a tag that has a password, because these need /rename.
	 * @param si What the player has chosen.
	 * @param client The player.
	 */
	void CreateNewCharacter(SCreateCharacterInfo const& si, ClientId& client)
	{
		// Only members can use the tag of a group. They rename a character, because /rename asks for the password.
		const std::wstring charName(si.wszCharname);
		const auto tag = global->tagList.FindTagOfCharacter(charName);
		const bool isProtected = tag != global->tagList.tags.end() && !tag->renamePassword.empty();
		const bool hasOtherLetters = std::ranges::any_of(charName, [](wchar_t ch) { return ch > 0x7F; });
		if (isProtected || (global->config.asciiNamesOnly && hasOtherLetters))
			RefuseNewCharacter(client);
	}

	/**
	 * @brief Called when a player deletes a character. Forgets when it was renamed.
	 * @param charFilename The character file.
	 * @param client The player.
	 */
	void DeleteCharacter(const std::string& charFilename, ClientId& client)
	{
		const std::string folder = Hk::Client::GetAccountFolder(Hk::Client::GetAccountByClientID(client));
		if (std::filesystem::exists(folder + "rename.ini"))
			IniDelete(folder + "rename.ini", "General", wstos(IniGetWS(folder + charFilename, "Player", "Name", L"")));
	}

	/**
	 * @brief Called when a player selects a character. Remembers when their tag was last used.
	 * @param charFilename The character file.
	 * @param client The player.
	 */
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

	/**
	 * @brief Renames a character that is offline.
	 * @param charName The name of the character.
	 * @param newCharName The new name.
	 */
	void RenameCharacter(const std::wstring& charName, const std::wstring& newCharName)
	{
		ThrowIfFailed(Hk::Player::Rename(charName, newCharName, false));

		MailManager::i()->UpdateCharacterName(wstos(charName), wstos(newCharName));
	}

	/**
	 * @brief Finds out why a character can't get a name.
	 * @param name The name.
	 * @param password The password for the tag, if there is one in the name.
	 * @return The reason, or an empty text if they can.
	 */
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

	/**
	 * @brief The command /rename: gives the character another name.
	 * @param client The player.
	 * @param newCharName The new name.
	 * @param password The password for the tag, if there is one in the name.
	 */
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

		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		// If the server finds something wrong with a player when it saves the character, it kicks them
		Hk::Player::SaveChar(charname);
		if (!Hk::Client::IsValidClientID(client))
			return;

		if (!Hk::Player::CanPay(client, global->config.renameCost))
			return;

		const std::string renameFile = Hk::Client::GetAccountFolder(Hk::Client::GetAccountByClientID(client)) + "rename.ini";

		// In the first five minutes, the player can still change the name again
		if (uint lastRenameTime = IniGetI(renameFile, "General", wstos(charname), 0);
		    (lastRenameTime + 300) < Hk::Time::GetUnixSeconds() && (lastRenameTime + global->config.renameWaitTime) > Hk::Time::GetUnixSeconds())
		{
			PrintUserCmdText(client, L"You have renamed this character too recently.");
			return;
		}

		Hk::Player::RemoveCash(charname, global->config.renameCost);

		IniWrite(renameFile, "General", wstos(newCharName), std::to_string(Hk::Time::GetUnixSeconds()));
		global->offlineChanges.Add(wstos(std::format(L"User rename {} to {} ({})", charname, newCharName, Hk::Client::GetAccountIdByClientID(client))),
		    {charname},
		    L"Updating character, please wait 10 seconds before reconnecting",
		    [charname, newCharName] { RenameCharacter(charname, newCharName); });
	}

	const std::vector<Timer> timers = {{[] { global->offlineChanges.Process(); }, 5}};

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

using namespace Plugins::Rename;
REFL_AUTO(type(Config), field(renameCost, AttrHelp("What it costs to rename a character, in credits.")),
    field(renameWaitTime, AttrHelp("How long players have to wait until they can rename a character again, in seconds. For example 86400 for a day.")),
    field(moveCost, AttrHelp("What it costs to move a character, in credits.")),
    field(tagCost, AttrHelp("What it costs to protect the tag of a clan with /tag create, in credits. Only players who know its password can use it then.")),
    field(asciiNamesOnly, AttrHelp("Only allows letters without accents, digits and the usual signs in names.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Rename");
	pi->shortName("rename");
	pi->description("Players can rename their characters, move them to another account, and protect the tag of their clan with a password.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CreateNewCharacter, &CreateNewCharacter);
	pi->emplaceHook(HookedCall::IServerImpl__DestroyCharacter, &DeleteCharacter);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
