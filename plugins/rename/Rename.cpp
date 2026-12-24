/**
 * @date Feb 2010
 * @author Cannon, ported by Raikkonen
 * @defgroup Rename Rename
 * @brief
 * The plugin allows players to rename their characters, move them between accounts and
 * create password-protected player tags.
 *
 * @paragraph cmds Player Commands
 * maketag <tag> <master password> <description> - registers a tag and creates master password used to manage password used for renames using the tag
 * droptag <tag> <master password> - deregisters the player tag
 * tagpass <tag> <master password> <rename password> - sets the password used to apply the tag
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
 * @paragraph configuration Configuration
 * @code
 * {
 *     "asciiCharNameOnly": false,
 *     "enableMoveChar": true,
 *     "enableRename": true,
 *     "enableTagProtection": false,
 *     "makeTagCost": 2500000,
 *     "moveCost": 0,
 *     "renameCost": 0,
 *     "renameTimeLimit": 0
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "Rename.h"

namespace Plugins::Rename
{
	const auto global = std::make_unique<Global>();
	void LoadSettings()
	{
		global->tagList = Serializer::JsonToObject<TagList>();
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());
	}

	void SaveSettings()
	{
		Serializer::SaveToJson(global->tagList);
	}

	//! Stops the character from being created, and sends the list of characters again so that the client does not wait for the new one.
	bool RefuseNewCharacter(ClientId client)
	{
		global->returnCode = ReturnCode::SkipAll;
		Server.CharacterInfoReq(client, true);
		return true;
	}

	bool CreateNewCharacter(SCreateCharacterInfo const& si, ClientId& client)
	{
		if (global->config->enableTagProtection)
		{
			// If this ship name starts with a restricted tag then the ship may only be created using rename and the faction password
			const std::wstring charName(si.wszCharname);
			if (const auto& tag = global->tagList.FindTagOfCharacter(charName); tag != global->tagList.tags.end() && !tag->renamePassword.empty())
				return RefuseNewCharacter(client);

			// If this ship name is too short, reject the request
			if (charName.size() < MinCharacterNameLength + 1)
				return RefuseNewCharacter(client);
		}

		if (global->config->asciiCharNameOnly)
		{
			const std::wstring charname(si.wszCharname);
			for (const wchar_t ch : charname)
			{
				if (ch & 0xFF80)
					return RefuseNewCharacter(client);
			}
		}

		return false;
	}

	bool DeleteCharacter(const std::string& charFilename, ClientId& client)
	{
		const std::string accDir = Hk::Client::GetAccountFolder(Hk::Client::GetAccountByClientID(client));
		const std::string renameIniDir = accDir + "rename.ini";
		if (!std::filesystem::exists(renameIniDir))
			return true;

		const std::string charDir = accDir + charFilename;
		std::wstring charName = IniGetWS(charDir, "Player", "Name", L"");

		IniDelete(renameIniDir, "General", wstos(charName));

		return true;
	}

	// Update the tag list when a character is selected update the tag list to
	// indicate that this tag is in use. If a tag is not used after 60 days, remove
	// it.
	void CharacterSelect_AFTER([[maybe_unused]] const std::string& charFilename, ClientId& client)
	{
		if (!global->config->enableTagProtection)
			return;

		const auto charName = Hk::Client::GetCharacterNameByID(client);
		if (const auto& tag = global->tagList.FindTagOfCharacter(charName.value()); tag != global->tagList.tags.end() && !tag->renamePassword.empty())
		{
			tag->lastAccess = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		}
	}

	void UserCmd_MakeTag(ClientId client, const std::wstring& tag, const std::wstring& pass, const Text& description)
	{
		if (!global->config->enableTagProtection)
		{
			PrintUserCmdText(client, L"Command disabled");
			return;
		}

		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"ERR Not in base");
			return;
		}

		if (tag.size() < MinCharacterNameLength)
		{
			PrintUserCmdText(client, L"ERR Tag too short");
			return;
		}

		// If this tag is in use then reject the request.
		if (global->tagList.FindConflictingTag(tag) != global->tagList.tags.end())
		{
			PrintUserCmdText(client, L"ERR Tag already exists or conflicts with existing tag");
			return;
		}

		// Save character and exit if kicked on save.
		const auto charName = Hk::Client::GetCharacterNameByID(client);
		Hk::Player::SaveChar(charName.value());
		if (Hk::Client::GetClientIdFromCharName(charName.value()) == UINT_MAX)
			return;

		if (const auto iCash = Hk::Player::GetCash(client); global->config->makeTagCost > 0 && iCash < global->config->makeTagCost)
		{
			PrintUserCmdText(client, L"ERR Insufficient credits");
			return;
		}

		Hk::Player::RemoveCash(client, global->config->makeTagCost);

		TagData data;

		data.masterPassword = pass;
		data.renamePassword = L"";
		data.lastAccess = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
		data.description = description;
		data.tag = tag;
		global->tagList.tags.emplace_back(data);

		PrintUserCmdText(client, std::format(L"Created faction tag {} with master password {}", tag, pass));
		AddLog(LogType::Normal,
		    LogLevel::Info,
		    wstos(std::format(L"Tag {} created by {} ({})", tag, charName.value(), Hk::Client::GetAccountIdByClientID(client))));
		SaveSettings();
	}

	void UserCmd_DropTag(ClientId client, const std::wstring& tag, const std::wstring& pass)
	{
		if (!global->config->enableTagProtection)
		{
			PrintUserCmdText(client, L"Command disabled");
			return;
		}

		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		// If this tag is in use then reject the request.
		if (const auto& data = global->tagList.FindTag(tag); data != global->tagList.tags.end() && pass == data->masterPassword)
		{
			const auto [first, last] = std::ranges::remove_if(global->tagList.tags, [&tag](const TagData& tg) { return tg.tag == tag; });
			global->tagList.tags.erase(first, last);
			SaveSettings();
			PrintUserCmdText(client, L"OK Tag dropped");
			AddLog(
			    LogType::Normal, LogLevel::Info, wstos(std::format(L"Tag {} dropped by {} ({})", tag, charname, Hk::Client::GetAccountIdByClientID(client))));
			return;
		}

		PrintUserCmdText(client, L"ERR tag or master password are invalid");
	}

	// Make tag password
	void UserCmd_SetTagPass(ClientId client, const std::wstring& tag, const std::wstring& masterPassword, const std::wstring& renamePassword)
	{
		if (global->config->enableTagProtection)
		{
			// If this tag is in use then reject the request.
			if (const auto& data = global->tagList.FindTag(tag); data != global->tagList.tags.end() && masterPassword == data->masterPassword)
			{
				data->renamePassword = renamePassword;
				SaveSettings();
				PrintUserCmdText(client, std::format(L"OK Created rename password {} for tag {}", renamePassword, tag));
				return;
			}
			PrintUserCmdText(client, L"ERR tag or master password are invalid");
		}
		else
		{
			PrintUserCmdText(client, L"Command disabled");
		}
	}

	/// Kicks everyone from this account, so that nobody uses its characters.
	void KickFromAccount(CAccount* acc)
	{
		Hk::Client::LockAccountAccess(acc, true);
		Hk::Client::UnlockAccountAccess(acc);
	}

	void MoveCharFile(const std::string& sourceFile, const std::string& destFile)
	{
		if (!::MoveFileExA(sourceFile.c_str(), destFile.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH))
			throw std::runtime_error("move failed");
		if (std::filesystem::exists(sourceFile))
			throw std::runtime_error("src still exists");
		if (!std::filesystem::exists(destFile))
			throw std::runtime_error("dest does not exist");
	}

	/// Renames a character that is offline.
	void RenameCharacter(const std::wstring& charName, const std::wstring& newCharName)
	{
		CAccount* acc = Hk::Client::GetAccountByCharName(charName).value();
		const auto sourceFile = Hk::Client::GetCharFilePath(acc, charName);
		const auto destFile = Hk::Client::GetCharFilePath(acc, newCharName);

		KickFromAccount(acc);
		MoveCharFile(sourceFile, destFile);
		OfflineChanges::EditCharFile(destFile, [&] { IniWriteW(destFile, "Player", "Name", newCharName); });

		// Update any mail references this character had before
		MailManager::i()->UpdateCharacterName(wstos(charName), wstos(newCharName));
	}

	/// Moves a character to the account of another one. Both are offline.
	void MoveCharacter(const std::wstring& destinationCharName, const std::wstring& movingCharName)
	{
		CAccount* acc = Hk::Client::GetAccountByCharName(destinationCharName).value();
		CAccount* oldAcc = Hk::Client::GetAccountByCharName(movingCharName).value();
		const auto sourceFile = Hk::Client::GetCharFilePath(oldAcc, movingCharName);
		const auto destFile = Hk::Client::GetCharFilePath(acc, movingCharName);

		KickFromAccount(acc);
		KickFromAccount(oldAcc);
		MoveCharFile(sourceFile, destFile);

		// The time of the last rename belongs to the character
		const std::string oldRenameIni = Hk::Client::GetAccountFolder(oldAcc) + "rename.ini";
		if (const std::wstring lastRename = IniGetWS(oldRenameIni, "General", wstos(movingCharName), L""); !lastRename.empty())
		{
			IniWriteW(Hk::Client::GetAccountFolder(acc) + "rename.ini", "General", wstos(movingCharName), lastRename);
			IniDelete(oldRenameIni, "General", wstos(movingCharName));
		}
	}

	const std::vector<Timer> timers = {{[] { global->offlineChanges.Process(); }, 5}};

	/// Returns an empty text if a character can get the name.
	static std::wstring GetProblemWithName(const std::wstring& name, const std::optional<std::wstring>& password)
	{
		// Without protected tags there are no passwords, so what looks like one is the rest of a name with spaces.
		if (password && !global->config->enableTagProtection)
			return L"ERR Space characters not allowed in name";

		if (Hk::Client::GetAccountByCharName(name).has_value())
			return L"ERR Name already exists";

		if (name.length() > 23)
			return L"ERR Name too long";

		if (name.length() < MinCharacterNameLength)
			return L"ERR Name too short";

		if (!global->config->enableTagProtection)
			return L"";

		const auto& tags = global->tagList.tags;
		const auto owned = std::ranges::find_if(tags, [&name](const auto& tag) { return name.starts_with(tag.tag) && !tag.renamePassword.empty(); });
		if (owned == tags.end())
			return L"";

		if (!password)
			return L"ERR Name starts with an owned tag. Password is required.";

		if (*password != owned->masterPassword && *password != owned->renamePassword)
			return L"ERR Name starts with an owned tag. Password is wrong.";

		return L"";
	}

	void UserCmd_Rename(ClientId client, const std::wstring& newCharName, const std::optional<std::wstring>& password)
	{
		if (!global->config->enableRename)
		{
			PrintUserCmdText(client, L"Command disabled");
			return;
		}

		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"ERR Not in base");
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
			PrintUserCmdText(client, L"ERR Insufficient credits");
			return;
		}

		// Read the last time a rename was done on this character
		const std::string renameFile = Hk::Client::GetAccountFolder(Hk::Client::GetAccountByClientID(client)) + "rename.ini";

		// If a rename was done recently by this player then reject the request.
		// I know that time() returns time_t...shouldn't matter for a few years
		// yet.
		if (uint lastRenameTime = IniGetI(renameFile, "General", wstos(charname), 0);
		    (lastRenameTime + 300) < Hk::Time::GetUnixSeconds() && (lastRenameTime + global->config->renameTimeLimit) > Hk::Time::GetUnixSeconds())
		{
			PrintUserCmdText(client, L"ERR Rename time limit");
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

	/** Process a set the move char code command */
	void UserCmd_SetMoveCharCode(ClientId client, const std::wstring& code)
	{
		if (!global->config->enableMoveChar)
		{
			PrintUserCmdText(client, L"Command disabled");
			return;
		}

		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));
		std::string scFile = GetUserFilePath(charname, "-movechar.ini");
		if (scFile.empty())
		{
			PrintUserCmdText(client, L"ERR Character does not exist");
			return;
		}

		if (code == L"none")
		{
			IniWriteW(scFile, "Settings", "Code", L"");
			PrintUserCmdText(client, L"OK Movechar code cleared");
		}
		else
		{
			IniWriteW(scFile, "Settings", "Code", code);
			PrintUserCmdText(client, L"OK Movechar code set to " + code);
		}
	}

	static bool IsBanned(const std::wstring& charname)
	{
		std::error_code error;
		return std::filesystem::exists(Hk::Client::GetAccountFolder(Hk::Client::GetAccountByCharName(charname).value()) + "banned", error);
	}

	/**
	 Move a character from a remote account into this one.
	*/
	void UserCmd_MoveChar(ClientId client, const std::wstring& movingCharName, const std::wstring& code)
	{
		if (!global->config->enableMoveChar)
		{
			PrintUserCmdText(client, L"Command disabled");
			return;
		}

		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(base.error()));
			return;
		}

		// Get the target account directory.
		std::string scFile = GetUserFilePath(movingCharName, "-movechar.ini");
		if (scFile.empty())
		{
			PrintUserCmdText(client, L"ERR Character does not exist");
			return;
		}

		// Check the move char code. Without one, the owner has not allowed anyone to move the character.
		if (std::wstring targetCode = IniGetWS(scFile, "Settings", "Code", L""); targetCode.empty() || targetCode != code)
		{
			PrintUserCmdText(client, L"ERR Move character access denied");
			return;
		}

		// Prevent ships from banned accounts from being moved.
		if (IsBanned(movingCharName))
		{
			PrintUserCmdText(client, L"ERR not permitted");
			return;
		}

		std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		// Saving the characters forces an anti-cheat checks and fixes
		// up a multitude of other problems.
		Hk::Player::SaveChar(charname);
		Hk::Player::SaveChar(movingCharName);

		// Read the current number of credits for the player
		// and check that the character has enough cash.
		const auto cash = Hk::Player::GetCash(charname);
		if (cash.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
			return;
		}

		if (global->config->moveCost > 0 && cash.value() < global->config->moveCost)
		{
			PrintUserCmdText(client, L"ERR Insufficient credits");
			return;
		}

		// Check there is room in this account.
		CAccount const* acc = Players.FindAccountFromClientID(client);
		if (acc && acc->iNumberOfCharacters >= 5)
		{
			PrintUserCmdText(client, L"ERR Too many characters in account");
			return;
		}

		const auto sourceAcc = Hk::Client::GetAccountByCharName(movingCharName);

		// Remove cash if we're charging for it.
		if (global->config->moveCost > 0)
		{
			Hk::Player::RemoveCash(charname, global->config->moveCost);
		}

		Hk::Player::SaveChar(charname);

		// Delete the move code
		::DeleteFileA(scFile.c_str());

		global->offlineChanges.Add(wstos(std::format(L"Move of character {} from {} to {}",
		                               movingCharName,
		                               Hk::Client::GetAccountID(sourceAcc.value()).value(),
		                               Hk::Client::GetAccountIdByClientID(client))),
		    {charname, movingCharName},
		    L"Moving character, please wait 10 seconds before reconnecting",
		    [charname, movingCharName] { MoveCharacter(charname, movingCharName); });
	}

	/// Set the move char code for all characters in the account
	void AdminCmd_SetAccMoveCode(CCmds* cmds, const CharacterName& charname, const std::wstring& code)
	{
		// Don't indicate an error if moving is disabled.
		if (!global->config->enableMoveChar)
			return;

		const auto acc = Hk::Client::GetAccountByCharName(charname);

		if (acc.has_error())
		{
			cmds->Print("ERR Charname not found");
			return;
		}

		const std::string folder = Hk::Client::GetAccountFolder(acc.value());
		const std::string path = folder + "*.fl";

		// Open the directory iterator.
		WIN32_FIND_DATA FindFileData;
		HANDLE hFileFind = FindFirstFile(path.c_str(), &FindFileData);
		if (hFileFind == INVALID_HANDLE_VALUE)
		{
			cmds->Print("ERR Account directory not found");
			return;
		}

		// Iterate it
		do
		{
			std::string charFile = FindFileData.cFileName;
			std::string moveCodeFile = folder + charFile.substr(0, charFile.size() - 3) + "-movechar.ini";
			if (code == L"none")
			{
				IniWriteW(moveCodeFile, "Settings", "Code", L"");
				cmds->Print(std::format("OK Movechar code cleared on {} \n", charFile));
			}
			else
			{
				IniWriteW(moveCodeFile, "Settings", "Code", code);
				cmds->Print(std::format("OK Movechar code set to {} on {} \n", wstos(code), charFile));
			}
		} while (FindNextFile(hFileFind, &FindFileData));
		FindClose(hFileFind);

		cmds->Print("OK");
	}

	/// List all tags, with their passwords
	void AdminCmd_ShowTags(CCmds* cmds)
	{
		const auto curr_time = Hk::Time::GetUnixSeconds();
		for (const auto& tag : global->tagList.tags)
		{
			auto last_access = static_cast<int>(tag.lastAccess);
			int days = (curr_time - last_access) / (24 * 3600);
			cmds->Print(wstos(std::format(L"tag={} master_password={} rename_password={} last_access={} days description={}\n",
			    tag.tag,
			    tag.masterPassword,
			    tag.renamePassword,
			    days,
			    tag.description)));
		}
		cmds->Print("OK");
	}

	void AdminCmd_AddTag(CCmds* cmds, const std::wstring& tag, const std::wstring& password, const Text& description)
	{
		if (tag.size() < 3)
		{
			cmds->Print("ERR Tag too short");
			return;
		}

		// If this tag is in use then reject the request.
		if (global->tagList.FindConflictingTag(tag) != global->tagList.tags.end())
		{
			cmds->Print("ERR Tag already exists or conflicts with another tag\n");
			return;
		}

		TagData data;
		data.tag = tag;
		data.masterPassword = password;
		data.renamePassword = L"";
		data.lastAccess = Hk::Time::GetUnixSeconds();
		data.description = description;
		cmds->Print(wstos(std::format(L"Created faction tag {} with master password {}", tag, password)));
		global->tagList.tags.emplace_back(data);
		SaveSettings();
	}

	void AdminCmd_DropTag(CCmds* cmds, const std::wstring& tag)
	{
		if (global->tagList.FindTag(tag) != global->tagList.tags.end())
		{
			auto [first, last] = std::ranges::remove_if(global->tagList.tags, [&tag](const TagData& tg) { return tg.tag == tag; });

			global->tagList.tags.erase(first, last);
			SaveSettings();
			cmds->Print("OK Tag dropped");
			return;
		}

		cmds->Print("ERR tag is invalid");
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/maketag", L"<tag> <master password> <description>", UserCmd_MakeTag,
	        L"Creates a faction tag and prevents others from creating said tag without a password."),
	    PlayerCommand(L"/droptag", L"<tag> <master password>", UserCmd_DropTag, L"Deletes a faction tag"),
	    PlayerCommand(L"/tagpass", L"<tag> <master password> <rename password>", UserCmd_SetTagPass,
	        L"Set the passwords. Master is to manage the tag. Rename is the password to give to people who you wish to use the tag with the /rename command."),
	    PlayerCommand(L"/rename", L"<charname> [password]", UserCmd_Rename, L"Renames the current character"),
	    PlayerCommand(L"/movechar", L"<charname> <code>", UserCmd_MoveChar, L"Move a character from a remote account into this one"),
	    PlayerCommand(L"/movecode", L"<code>", UserCmd_SetMoveCharCode,
	        L"Set the code that is needed to move this character to another account. The code \"none\" stops anyone from moving it."),
	};

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"setaccmovecode", L"<charname> <code>", AdminCmd_SetAccMoveCode,
	        L"Sets the code with which a character can be moved to another account."),
	    AdminCommand(RIGHT_SUPERADMIN, L"showtags", L"", AdminCmd_ShowTags, L"Lists the tags that are reserved for clans."),
	    AdminCommand(RIGHT_SUPERADMIN, L"addtag", L"<tag> <master password> <description>", AdminCmd_AddTag, L"Reserves a tag for a clan."),
	    WithConfirmation(AdminCommand(RIGHT_SUPERADMIN, L"droptag", L"<tag>", AdminCmd_DropTag, L"Gives a reserved tag free again.")),
	};

	std::vector<TagData>::iterator TagList::FindTag(const std::wstring& tag)
	{
		return std::ranges::find_if(tags, [&tag](const TagData& data) { return data.tag == tag; });
	}

	std::vector<TagData>::iterator TagList::FindTagOfCharacter(const std::wstring& charName)
	{
		return std::ranges::find_if(tags, [&charName](const TagData& data) { return charName.starts_with(data.tag); });
	}

	std::vector<TagData>::iterator TagList::FindConflictingTag(const std::wstring& tag)
	{
		return std::ranges::find_if(tags, [&tag](const TagData& data) { return tag.starts_with(data.tag) || data.tag.starts_with(tag); });
	}
} // namespace Plugins::Rename

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::Rename;
REFL_AUTO(type(TagData), field(tag), field(masterPassword), field(renamePassword), field(lastAccess), field(description));
REFL_AUTO(type(TagList), field(tags));
REFL_AUTO(type(Config), field(enableRename, AttrHelp("Lets players rename their characters.")),
    field(enableMoveChar, AttrHelp("Lets players move characters to another account.")),
    field(moveCost, AttrHelp("What it costs to move a character, in credits.")),
    field(renameCost, AttrHelp("What it costs to rename a character, in credits.")),
    field(renameTimeLimit, AttrHelp("How long players have to wait until they can rename a character again, in seconds.")),
    field(enableTagProtection, AttrHelp("Only lets players who know the password use the tag of a clan in their name.")),
    field(asciiCharNameOnly, AttrHelp("Only allows characters of the ASCII table in names.")),
    field(makeTagCost, AttrHelp("What it costs to protect a tag, in credits.")));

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
