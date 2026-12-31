#include "Rename.hpp"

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
	 * @brief Finds out why the letters of a name are not allowed.
	 * @param name The name.
	 * @return The reason, or an empty text if they are.
	 */
	static std::wstring GetProblemWithLetters(const std::wstring& name)
	{
		const auto& config = global->config;
		const auto isAscii = [](wchar_t letter) {
			return letter <= 0x7F;
		};
		if (config.asciiNamesOnly && !std::ranges::all_of(name, isAscii))
			return L"Names can only have letters without accents, digits and the usual signs.";

		const auto isAllowed = [&](wchar_t letter) {
			return (isAscii(letter) && iswalnum(letter)) || config.allowedSigns.find(letter) != std::wstring::npos;
		};
		if (!config.allowedSigns.empty() && !std::ranges::all_of(name, isAllowed))
			return std::format(L"Names can only have letters without accents, digits and these signs: {}", config.allowedSigns);

		constexpr int UNREADABLE = 4;
		const auto isLine = [](wchar_t letter) {
			return letter == L'l' || letter == L'I';
		};
		if (config.refuseUnreadableNames && !std::ranges::search_n(name, UNREADABLE, true, {}, isLine).empty())
			return L"Names can't have so many l and I in a row, because nobody can read them.";
		return L"";
	}

	/**
	 * @brief Called when a player creates a character. Refuses names with a tag that has a password, because these need /rename.
	 * @param characterInfo What the player has chosen.
	 * @param client The player.
	 */
	void CreateNewCharacter(SCreateCharacterInfo const& characterInfo, ClientId& client)
	{
		// Only members can use the tag of a group. They rename a character, because /rename asks for the password.
		const std::wstring characterName(characterInfo.wszCharname);
		const auto tag = global->tagList.FindTagOfCharacter(characterName);
		const bool isProtected = tag != global->tagList.tags.end() && !tag->renamePassword.empty();
		if (isProtected || !GetProblemWithLetters(characterName).empty())
			RefuseNewCharacter(client);
	}

	/** @brief Where the time of the last rename of a character is. */
	struct RenameTimePlace
	{
		std::string file;
		std::string key;

		/**
		 * @brief Finds the place for a character, whether there is a time or not.
		 * @param account The account of the character.
		 * @param characterName The name of the character.
		 */
		RenameTimePlace(const CAccount* account, const std::wstring& characterName)
		    : file(Hk::Client::GetAccountFolder(account) + "rename.ini"),
		      // Not the name of the character, because Windows takes "[LN]-Bob" for the beginning of a section
		      key(std::filesystem::path(Hk::Client::GetCharFilePath(account, characterName)).stem().string())
		{
		}
	};

	/** @brief Finds when a character was last renamed. */
	uint GetRenameTime(const CAccount* account, const std::wstring& characterName)
	{
		const RenameTimePlace place(account, characterName);
		return IniGetI(place.file, "General", place.key, 0);
	}

	/** @brief Remembers when a character was last renamed. */
	void SetRenameTime(const CAccount* account, const std::wstring& characterName, uint time)
	{
		const RenameTimePlace place(account, characterName);
		if (time > 0)
			IniWrite(place.file, "General", place.key, std::to_string(time));
		else if (std::filesystem::exists(place.file))
			IniDelete(place.file, "General", place.key);
	}

	/**
	 * @brief Called when a player deletes a character. Forgets when it was renamed.
	 * @param characterId The character file.
	 * @param client The player.
	 */
	void DeleteCharacter(const CHARACTER_ID& characterId, ClientId& client)
	{
		const CAccount* account = Hk::Client::GetAccountByClientID(client);
		SetRenameTime(account, CharacterFile::Read(Hk::Client::GetAccountFolder(account) + characterId.szCharFilename).GetName(), 0);
	}

	/**
	 * @brief Called when a player selects a character. Remembers when their tag was last used.
	 * @param characterFileName The character file.
	 * @param client The player.
	 */
	void AfterCharacterSelect([[maybe_unused]] const std::string& characterFileName, ClientId& client)
	{
		const auto characterName = Hk::Client::GetCharacterNameByID(client);
		if (characterName.has_error())
			return;

		if (const auto& tag = global->tagList.FindTagOfCharacter(characterName.value()); tag != global->tagList.tags.end() && !tag->renamePassword.empty())
		{
			tag->lastAccess = Hk::Time::GetUnixSeconds();
		}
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

		if (name.length() < MINIMUM_NAME_LENGTH)
			return std::format(L"The name has to have at least {} characters.", MINIMUM_NAME_LENGTH);

		// Players can't type these after /rename, but another plugin could ask for such a name
		if (std::ranges::any_of(name, [](wchar_t letter) { return iswspace(letter) || iswcntrl(letter); }))
			return L"Names can't have spaces.";

		if (const auto problem = GetProblemWithLetters(name); !problem.empty())
			return problem;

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

	/** @brief Finds out why a character can't pay for something. */
	std::wstring GetProblemWithCost(const std::wstring& characterName, uint cost)
	{
		const auto cash = Hk::Player::GetCash(characterName);
		if (cash.has_error())
			return Hk::Err::ErrGetText(cash.error());
		if (cash.value() < cost)
			return std::format(L"This costs {} credits, but you only have {}.", ToMoneyStr(cost), ToMoneyStr(cash.value()));
		return L"";
	}

	/** @brief Takes the price for something that has worked. */
	void Pay(const std::wstring& characterName, uint cost)
	{
		if (cost == 0)
			return;
		if (const auto payment = Hk::Player::RemoveCash(characterName, cost); payment.has_error())
			AddLog(LogType::Normal,
			    LogLevel::Err,
			    ToNarrow(std::format(L"{} has not paid the {} credits ({})", characterName, cost, Hk::Err::ErrGetText(payment.error()))));
	}

	/** @brief Finds out why a character can't be renamed: the name, the price, or that it was renamed not long ago. */
	std::wstring GetProblemWithRename(const std::wstring& characterName, const std::wstring& newCharacterName, const std::optional<std::wstring>& password)
	{
		const auto account = Hk::Client::GetAccountByCharName(characterName);
		if (account.has_error())
			return Hk::Err::ErrGetText(account.error());

		if (const auto problem = GetProblemWithName(newCharacterName, password); !problem.empty())
			return problem;

		if (const auto problem = GetProblemWithCost(characterName, global->config.renameCost); !problem.empty())
			return problem;

		// In the first five minutes, the player can still change the name again
		const uint now = Hk::Time::GetUnixSeconds();
		if (const uint lastRenameTime = GetRenameTime(account.value(), characterName);
		    (lastRenameTime + 300) < now && (lastRenameTime + global->config.renameWaitTime) > now)
			return L"You have renamed this character too recently.";

		return L"";
	}

	/** @brief Renames a character that is offline, and takes the price from it. */
	std::wstring RenameCharacter(const std::wstring& characterName, const std::wstring& newCharacterName, const std::optional<std::wstring>& password)
	{
		if (Hk::Client::GetClientIdFromCharName(characterName).has_value())
			return L"This character is still in the game.";
		if (const auto problem = GetProblemWithRename(characterName, newCharacterName, password); !problem.empty())
			return problem;

		if (const auto rename = Hk::Player::Rename(characterName, newCharacterName, false); rename.has_error())
			return Hk::Err::ErrGetText(rename.error());
		if (const auto account = Hk::Client::GetAccountByCharName(newCharacterName); account.has_value())
			SetRenameTime(account.value(), newCharacterName, Hk::Time::GetUnixSeconds());

		// Only now, so that nobody pays for a name that they did not get
		Pay(newCharacterName, global->config.renameCost);
		return L"";
	}

	/** @brief Lets other plugins use the functions of this one. */
	RenameCommunicator::RenameCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->GetCost = [] {
			return global->config.renameCost;
		};
		this->GetProblem = GetProblemWithRename;
		this->Rename = RenameCharacter;
	}

	/**
	 * @brief The command /rename: gives the character another name.
	 * @param client The player.
	 * @param newCharacterName The new name.
	 * @param password The password for the tag, if there is one in the name.
	 */
	void UserCmdRename(ClientId client, const std::wstring& newCharacterName, const std::optional<std::wstring>& password)
	{
		if (auto base = Hk::Player::GetCurrentBase(client); base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return;
		}

		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
		if (const auto problem = GetProblemWithRename(characterName, newCharacterName, password); !problem.empty())
		{
			PrintUserCmdText(client, problem);
			return;
		}

		// If the server finds something wrong with a player when it saves the character, it kicks them
		Hk::Player::SaveChar(characterName);
		if (!Hk::Client::IsValidClientID(client))
			return;

		global->offlineChanges.Add(
		    ToNarrow(std::format(L"User rename {} to {} ({})", characterName, newCharacterName, Hk::Client::GetAccountIdByClientID(client))),
		    {characterName},
		    L"Updating character, please wait 10 seconds before reconnecting",
		    [characterName, newCharacterName, password] {
			    if (const auto problem = RenameCharacter(characterName, newCharacterName, password); !problem.empty())
				    throw std::runtime_error(ToNarrow(problem));
		    });
	}

	const std::vector<Timer> timers = {{[] { global->offlineChanges.Process(); }, 5}};

	const std::vector commands = {
	    PlayerCommand(L"/tag create", L"<tag> <master password> <description>", UserCmdMakeTag,
	        L"Makes a tag yours, for example [LN], so that others can't start their names with it. You need the master password to change it later."),
	    PlayerCommand(L"/tag password", L"<tag> <master password> <new password>", UserCmdSetTagPass,
	        L"Sets the password for the members. They type it after the new name in /rename to use the tag."),
	    PlayerCommand(L"/tag delete", L"<tag> <master password>", UserCmdDropTag, L"Gives a tag free again."),
	    PlayerCommand(
	        L"/rename", L"<new name> [password]", UserCmdRename, L"Renames your character. A name with a protected tag needs the password of the tag."),
	    PlayerCommand(L"/movechar", L"<name> <code>", UserCmdMoveChar, L"Moves a character from another account to this one."),
	    PlayerCommand(L"/movecode", L"<code>", UserCmdSetMoveCharCode,
	        L"Sets the code that is needed to move this character to another account. The code \"none\" stops anyone from moving it."),
	};

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"setaccmovecode", L"<player> <code>", AdminCmdSetAccMoveCode,
	        L"Sets the code with which a character can be moved to another account."),
	    AdminCommand(RIGHT_SUPERADMIN, L"showtags", L"", AdminCmdShowTags, L"Lists the tags that are reserved for clans."),
	    AdminCommand(RIGHT_SUPERADMIN, L"addtag", L"<tag> <master password> <description>", AdminCmdAddTag, L"Reserves a tag for a clan."),
	    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"droptag", L"<tag>", AdminCmdDropTag, L"Gives a reserved tag free again.")),
	};
} // namespace Plugins::Rename

using namespace Plugins::Rename;

DefaultDllMainSettings(LoadSettings);

DescribePlugin("Rename", "rename", "Players can rename their characters, move them to another account, and protect the tag of their clan with a password.");

/**
 * @brief Tells FLHook about the plugin: its settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetAdminCommands(&adminCommands);
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(IServerImpl__CharacterSelect, &AfterCharacterSelect, After);
	info->AddHook(IServerImpl__CreateNewCharacter, &CreateNewCharacter);
	info->AddHook(IServerImpl__DestroyCharacter, &DeleteCharacter);
	info->AddHook(FLHook__MoveCharacter, &AfterMoveCharacter, After);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);

	global->communicator = std::make_unique<RenameCommunicator>(ExportPluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator.get());
}
