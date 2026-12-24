#include "Global.hpp"
#include "Features/Commands.hpp"
#include "Features/ShutdownTimer.hpp"

#include <ranges>

#define PRINT_OK() PrintUserCmdText(client, L"OK");
#define PRINT_DISABLED() PrintUserCmdText(client, L"Command disabled");

static std::string GetUserFile(ClientId client)
{
	return Hk::Client::GetAccountFolder(Players.FindAccountFromClientID(client)) + "flhookuser.ini";
}

enum class DeathMessages
{
	All = DIEMSG_ALL,
	System = DIEMSG_SYSTEM,
	Self = DIEMSG_SELF,
	None = DIEMSG_NONE,
};

static void UserCmd_SetDieMsg(ClientId client, DeathMessages shown)
{
	if (!FLHookConfig::i()->messages.dieMsg)
	{
		PRINT_DISABLED()
		return;
	}

	const auto dieMsg = static_cast<DIEMSGTYPE>(shown);

	// save to ini
	const std::string scUserFile = GetUserFile(client);
	IniWrite(scUserFile, "settings", "DieMsg", std::to_string(dieMsg));

	// save in ClientInfo
	ClientInfo[client].dieMsg = dieMsg;

	// send confirmation msg
	PRINT_OK()
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum class DeathMessageSize
{
	Small = CS_SMALL,
	Default = CS_DEFAULT,
};

static void UserCmd_SetDieMsgSize(ClientId client, DeathMessageSize size)
{
	if (!FLHookConfig::i()->userCommands.userCmdSetDieMsgSize)
	{
		PRINT_DISABLED()
		return;
	}

	const auto dieMsgSize = static_cast<CHATSIZE>(size);

	// save to ini
	const std::string scUserFile = GetUserFile(client);
	IniWrite(scUserFile, "Settings", "DieMsgSize", std::to_string(dieMsgSize));

	// save in ClientInfo
	ClientInfo[client].dieMsgSize = dieMsgSize;

	// send confirmation msg
	PRINT_OK()
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum class FontSize
{
	Small = CS_SMALL,
	Default = CS_DEFAULT,
	Big = CS_BIG,
};

enum class FontStyle
{
	Default = CST_DEFAULT,
	Bold = CST_BOLD,
	Italic = CST_ITALIC,
	Underline = CST_UNDERLINE,
};

static void UserCmd_SetChatFont(ClientId client, FontSize size, FontStyle style)
{
	if (!FLHookConfig::i()->userCommands.userCmdSetChatFont)
	{
		PRINT_DISABLED()
		return;
	}

	const auto chatSize = static_cast<CHATSIZE>(size);
	const auto chatStyle = static_cast<CHATSTYLE>(style);

	// save to ini
	const std::string scUserFile = GetUserFile(client);
	IniWrite(scUserFile, "settings", "ChatSize", std::to_string(chatSize));
	IniWrite(scUserFile, "settings", "ChatStyle", std::to_string(chatStyle));

	// save in ClientInfo
	ClientInfo[client].chatSize = chatSize;
	ClientInfo[client].chatStyle = chatStyle;

	// send confirmation msg
	PRINT_OK()
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

//! Returns false, and tells the player why, if that is not possible.
static bool AddToIgnoreList(ClientId client, const std::wstring& character, const std::wstring& flags)
{
	if (ClientInfo[client].lstIgnore.size() > FLHookConfig::i()->userCommands.userCmdMaxIgnoreList)
	{
		PrintUserCmdText(client, L"Error: Too many entries in the ignore list, please delete an entry first!");
		return false;
	}

	// save to ini
	const std::string scUserFile = GetUserFile(client);
	IniWriteW(scUserFile, "IgnoreList", std::to_string((int)ClientInfo[client].lstIgnore.size() + 1), character + L" " + flags);

	// save in ClientInfo
	IGNORE_INFO ii;
	ii.character = character;
	ii.wscFlags = flags;
	ClientInfo[client].lstIgnore.push_back(ii);
	return true;
}

static void UserCmd_Ignore(ClientId client, const std::wstring& character, const std::optional<std::wstring>& typedFlags)
{
	if (!FLHookConfig::i()->userCommands.userCmdIgnore)
	{
		PRINT_DISABLED()
		return;
	}

	const auto flags = ToLower(typedFlags.value_or(L""));
	if (flags.find_first_not_of(L"pi") != std::wstring::npos)
	{
		PrintUserCmdText(client,
		    L"Error: The flags can only be p (only affects private chat), i (matches every name that contains this one), or both.\n"
		    L"Example: \"/ignore fool pi\" ignores the private chat of all players whose name contains \"fool\".");
		return;
	}

	if (AddToIgnoreList(client, character, flags))
		PRINT_OK()
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum class IgnoreIdFlag
{
	P,
};

static void UserCmd_IgnoreID(ClientId client, const OnlinePlayerById& target, std::optional<IgnoreIdFlag> onlyPrivateChat)
{
	if (!FLHookConfig::i()->userCommands.userCmdIgnore)
	{
		PRINT_DISABLED()
		return;
	}

	if (AddToIgnoreList(client, target.name, onlyPrivateChat ? L"p" : L""))
		PrintUserCmdText(client, std::format(L"OK, \"{}\" added to ignore list", target.name));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void UserCmd_IgnoreList(ClientId client)
{
	if (!FLHookConfig::i()->userCommands.userCmdIgnore)
	{
		PRINT_DISABLED()
		return;
	}

	PrintUserCmdText(client, L"Id | Charactername | Flags");
	int i = 1;
	for (auto& ignore : ClientInfo[client].lstIgnore)
	{
		PrintUserCmdText(client, std::format(L"{} | {} | {}", i, ignore.character, ignore.wscFlags));
		i++;
	}

	// send confirmation msg
	PRINT_OK()
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void UserCmd_DelIgnore(ClientId client, const Text& ids)
{
	if (!FLHookConfig::i()->userCommands.userCmdIgnore)
	{
		PRINT_DISABLED()
		return;
	}

	std::wstring idToDelete = GetParam<std::wstring>(ids, L' ', 0);

	const std::string scUserFile = GetUserFile(client);

	if (!idToDelete.compare(L"*"))
	{ // delete all
		IniDelSection(scUserFile, "IgnoreList");
		ClientInfo[client].lstIgnore.clear();
		PRINT_OK()
		return;
	}

	std::list<uint> lstDelete;
	for (uint j = 1; !idToDelete.empty(); j++)
	{
		uint iId = ToInt(idToDelete);
		if (!iId || iId > ClientInfo[client].lstIgnore.size())
		{
			PrintUserCmdText(client, L"Error: Invalid Id");
			return;
		}

		lstDelete.push_back(iId);
		idToDelete = GetParam<std::wstring>(ids, L' ', j);
	}

	lstDelete.sort(std::greater<uint>());

	ClientInfo[client].lstIgnore.reverse();
	for (const auto& del : lstDelete)
	{
		uint iCurId = ClientInfo[client].lstIgnore.size();
		for (auto ignoreIt = ClientInfo[client].lstIgnore.begin(); ignoreIt != ClientInfo[client].lstIgnore.end(); ++ignoreIt)
		{
			if (iCurId == del)
			{
				ClientInfo[client].lstIgnore.erase(ignoreIt);
				break;
			}
			iCurId--;
		}
	}
	ClientInfo[client].lstIgnore.reverse();

	// send confirmation msg
	IniDelSection(scUserFile, "IgnoreList");
	int i = 1;
	for (const auto& ignore : ClientInfo[client].lstIgnore)
	{
		IniWriteW(scUserFile, "IgnoreList", std::to_string(i), ignore.character + L" " + ignore.wscFlags);
		i++;
	}
	PRINT_OK()
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

//! The name of the faction that the player belongs to, or nothing if there is none.
static std::wstring GetFactionName(ClientId client)
{
	const auto nickname = Hk::Player::GetAffiliation(client);
	if (nickname.has_error())
		return L"";

	uint faction = 0;
	uint name = 0;
	pub::Reputation::GetReputationGroup(faction, wstos(nickname.value()).c_str());
	pub::Reputation::GetGroupName(faction, name);
	return Hk::Message::GetWStringFromIdS(name);
}

static void UserCmd_List(ClientId client, const std::optional<Text>& name)
{
	uint count = 0;
	for (const auto& player : Hk::Admin::GetPlayers())
	{
		if (name && ToLower(player.character).find(ToLower(*name)) == std::wstring::npos)
			continue;

		auto line = std::format(L"{} = {}", player.client, player.character);
		if (const auto faction = GetFactionName(player.client); !faction.empty())
			line += std::format(L" [{}]", faction);
		if (const auto* ship = Archetype::GetShip(Players[player.client].shipArchetype))
			line += L" " + Hk::Message::GetWStringFromIdS(ship->iIdsName);
		PrintUserCmdText(client, line);
		count++;
	}
	PrintUserCmdText(client, count == 1 ? L"1 player" : std::format(L"{} players", count));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void UserCmd_ID(ClientId client)
{
	PrintUserCmdText(client, std::format(L"Your client-id: {}", client));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void UserCmd_NextRestart(ClientId client)
{
	const auto seconds = ShutdownTimer::GetSecondsUntilRestart();
	PrintUserCmdText(client, seconds ? std::format(L"The server restarts in {}.", ShutdownTimer::DescribeTime(*seconds)) : L"The server has no daily restart.");
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Invite_Player(ClientId client, const std::wstring& characterName)
{
	std::wstring XML = L"<TEXT>/i " + XMLText(characterName) + L"</TEXT>";
	char szBuf[0xFFFF];
	uint iRet = 0;
	if (Hk::Message::FMsgEncodeXML(XML, szBuf, sizeof szBuf, iRet).has_error())
	{
		PrintUserCmdText(client, L"Error: Could not encode XML");
		return;
	}

	CHAT_ID cId {};
	cId.iId = client;
	CHAT_ID cIdTo {};
	cIdTo.iId = 0x00010001;
	Server.SubmitChat(cId, iRet, szBuf, cIdTo, -1);
	PrintUserCmdText(client, std::format(L"You have invited {} to your group.", characterName));
}

static void UserCmd_Invite(ClientId client, const std::optional<OnlinePlayer>& player)
{
	if (player)
	{
		Invite_Player(client, player->name);
		return;
	}

	const auto target = Hk::Player::GetTargetClientID(client);
	if (target.has_error())
	{
		PrintUserCmdText(client, L"Error: Target the player that you want to invite, or use /invite <name>.");
		return;
	}

	Invite_Player(client, Hk::Client::GetCharacterNameByID(target.value()).value());
}

static void UserCmd_InviteID(ClientId client, const OnlinePlayerById& player)
{
	Invite_Player(client, player.name);
}

static void UserCmd_FactionInvite(ClientId client, const std::wstring& tag)
{
	if (tag.size() < 3)
	{
		PrintUserCmdText(client, L"Error: The tag has to be at least 3 characters long.");
		return;
	}

	const auto charnamePrefix = ToLower(tag);
	bool msgSent = false;

	for (const auto& player : Hk::Admin::GetPlayers())
	{
		if (ToLower(player.character).find(charnamePrefix) == std::string::npos)
			continue;

		if (player.client == client)
			continue;

		Invite_Player(client, player.character);
		msgSent = true;
	}

	if (!msgSent)
		PrintUserCmdText(client, L"ERR No chars found");
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void UserCmd_FLHookInfo(ClientId client)
{
	PrintUserCmdText(client, L"This server is running FLHook v" + VersionInformation);
	PrintUserCmdText(client, L"Running plugins:");

	bool bRunning = false;
	for (const auto& plugin : PluginManager::ir())
	{
		if (plugin->paused)
			continue;

		bRunning = true;
		PrintUserCmdText(client, std::format(L"- {}", stows(plugin->name)));
	}
	if (!bRunning)
		PrintUserCmdText(client, L"- none -");
}

enum class MailToDelete
{
	ReadOnly,
};

static void UserCmdDelAllMail(ClientId client, std::optional<MailToDelete> readOnly)
{
	const auto count = MailManager::i()->PurgeAllMail(client, readOnly.has_value());
	if (count.has_error())
	{
		PrintUserCmdText(client, std::format(L"Error deleting mail: {}", stows(count.error())));
		return;
	}

	PrintUserCmdText(client, std::format(L"Deleted {} mail", count.value()));
}

static void UserCmdDelMail(ClientId client, uint id)
{
	if (const auto err = MailManager::i()->DeleteMail(client, id); err.has_error())
	{
		PrintUserCmdText(client, std::format(L"Error deleting mail: {}", stows(err.error())));
		return;
	}

	PrintUserCmdText(client, L"Mail deleted");
}

static void UserCmdReadMail(ClientId client, uint id)
{
	const auto mail = MailManager::i()->GetMailById(client, id);
	if (mail.has_error())
	{
		PrintUserCmdText(client, std::format(L"Error retreiving mail: {}", stows(mail.error())));
		return;
	}

	const auto& item = mail.value();
	PrintUserCmdText(client, std::format(L"From: {}", stows(item.author)));
	PrintUserCmdText(client, std::format(L"Subject: {}", stows(item.subject)));
	PrintUserCmdText(client, std::format(L"Date: {:%F %T}", UnixToSysTime(item.timestamp)));
	PrintUserCmdText(client, stows(item.body));
}

enum class MailToList
{
	Unread,
};

static void UserCmdListMail(ClientId client, uint page, std::optional<MailToList> unread)
{
	if (page == 0)
	{
		PrintUserCmdText(client, L"Error: The first page is 1.");
		return;
	}

	const auto mail = MailManager::i()->GetMail(client, unread.has_value(), static_cast<int>(page));
	if (mail.has_error())
	{
		PrintUserCmdText(client, std::format(L"Error retreiving mail: {}", stows(mail.error())));
		return;
	}

	const auto& mailList = mail.value();
	if (mailList.empty())
	{
		PrintUserCmdText(client, L"You have no mail.");
		return;
	}

	PrintUserCmdText(client, std::format(L"Printing mail of page {}", page));
	for (const auto& item : mailList)
	{
		// |    Id.) Subject (unread) - Author - Time
		PrintUserCmdText(client,
		    stows(std::format(
		        "|    {}.) {} {}- {} - {:%F %T}", item.id, item.subject, item.unread ? "(unread) " : "", item.author, UnixToSysTime(item.timestamp))));
	}
}

static void UserCmdGiveCash(ClientId client, const OnlinePlayer& target, Credits cash)
{
	const auto clientCash = Hk::Player::GetCash(client);

	if (client == target.client)
	{
		PrintUserCmdText(client, L"Not sure this really accomplishes much, (Don't give cash to yourself.)");
		return;
	}

	if (clientCash.has_error())
	{
		PrintUserCmdText(client, Hk::Err::ErrGetText(clientCash.error()));
		return;
	}

	if (cash == 0)
	{
		PrintUserCmdText(client, std::format(L"Err: Invalid cash amount."));
		return;
	}

	if (clientCash.value() < cash)
	{
		PrintUserCmdText(
		    client, std::format(L"Err: You do not have enough cash, you only have {}, and are trying to give {}.", clientCash.value(), cash.value));
		return;
	}

	if (ClientInfo[client].iTradePartner || ClientInfo[target.client].iTradePartner)
	{
		PrintUserCmdText(client, L"Err: You cannot give cash while one of you is trading.");
		return;
	}

	// When the server saves a docked player, it runs the same checks. If they fail, it kicks the player without saving, so a sender
	// who isn't checked before would get the cash back that the target has already received.
	for (const uint player : {static_cast<uint>(client), target.client})
	{
		if (Hk::Player::AntiCheat(player).has_error())
		{
			PrintUserCmdText(client, L"Err: Transfer failed.");
			AddCheaterLog(player, std::format("Failed the check before a transfer of {} credits", cash.value));
			return;
		}
	}

	const auto removal = Hk::Player::RemoveCash(client, cash);

	if (removal.has_error())
	{
		PrintUserCmdText(client, Hk::Err::ErrGetText(removal.error()));
		return;
	}

	const auto addition = Hk::Player::AddCash(target.client, cash);

	if (addition.has_error())
	{
		PrintUserCmdText(client, Hk::Err::ErrGetText(addition.error()));
		return;
	}

	const auto amount = ToMoneyStr(cash.value);
	PrintUserCmdText(client, std::format(L"You have given {} credits to {}.", amount, target.name));
	PrintUserCmdText(target.client, std::format(L"{} has given you {} credits.", Hk::Client::GetCharacterNameByID(client).value(), amount));

	Hk::Player::SaveChar(client);
	Hk::Player::SaveChar(target.client);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

//! Lists e.g. "/bank deposit" and "/bank withdraw" for "/bank". Returns false if no command starts like that.
static bool ListSubCommands(ClientId client, const CommandTables& tables, const std::wstring& text)
{
	const auto commands = FindSubCommands(tables, text);
	for (const auto* command : commands)
		PrintUserCmdText(client, std::format(L"{} - {}", command->Syntax(), command->description));

	return !commands.empty();
}

static void UserCmd_Help(ClientId client, const std::optional<Text>& pageOrCommand)
{
	constexpr uint commandsPerPage = 10;

	if (const auto* config = FLHookConfig::c(); !config->userCommands.userCmdHelp)
	{
		PRINT_DISABLED()
		return;
	}

	const auto tables = GetPlayerCommands();
	const std::wstring arg = ToLower(Trim<std::wstring>(pageOrCommand.value_or(Text {})));

	if (arg.find_first_not_of(L"0123456789") != std::wstring::npos)
	{
		const auto text = arg.starts_with(L'/') ? arg : L"/" + arg;
		if (const auto* command = FindCommand(tables, text).command)
		{
			PrintUserCmdText(client, command->Syntax());
			PrintUserCmdText(client, command->description);
			for (const auto& shortcut : command->names | std::views::drop(1))
				PrintUserCmdText(client, std::format(L"Shortcut: {}", shortcut));
		}
		else if (!ListSubCommands(client, tables, text))
			PrintUserCmdText(client, std::format(L"Command '{}' not found. Use /help to list all commands.", arg));
		return;
	}

	// Sorted by name. If two commands share a name, only the first of them will ever run, so we don't list the other one.
	std::map<std::wstring, const Command*> commands;
	for (const auto* table : tables)
	{
		for (const auto& command : *table)
		{
			// Nobody can type a name like /s<0-9>, it stands for /s0 to /s9. The help of /setmsg explains these.
			if (command.names.front().find(L'<') == std::wstring::npos)
				commands.try_emplace(command.names.front(), &command);
		}
	}

	const uint pageCount = (commands.size() + commandsPerPage - 1) / commandsPerPage;
	const uint page = arg.empty() ? 1 : ToUInt(arg);
	if (page < 1 || page > pageCount)
	{
		PrintUserCmdText(client, std::format(L"Page not found. Use /help 1 to /help {}.", pageCount));
		return;
	}

	PrintUserCmdText(client, std::format(L"Commands (page {} of {}):", page, pageCount));
	for (const auto* command : commands | std::views::values | std::views::drop((page - 1) * commandsPerPage) | std::views::take(commandsPerPage))
		PrintUserCmdText(client, command->Syntax());

	if (page < pageCount)
		PrintUserCmdText(client, std::format(L"Use /help {} for the next page, or /help <command> for details.", page + 1));
	else
		PrintUserCmdText(client, L"Use /help <command> for details.");
}

const std::vector<Command> corePlayerCommands = {
    PlayerCommand(L"/set diemsg", L"<all/system/self/none>", UserCmd_SetDieMsg, L"Sets whose death messages you see."),
    PlayerCommand(L"/set diemsgsize", L"<small/default>", UserCmd_SetDieMsgSize, L"Sets the text size of death messages."),
    PlayerCommand(L"/set chatfont", L"<small/default/big> <default/bold/italic/underline>", UserCmd_SetChatFont, L"Sets the font of chat."),
    PlayerCommand(L"/ignorelist", L"", UserCmd_IgnoreList, L"Lists currently ignored players."),
    PlayerCommand(L"/delignore", L"<ids/*>", UserCmd_DelIgnore,
        L"Removes the entries with these IDs from the ignore list, e.g. \"/delignore 1 3\", or all of them with *."),
    PlayerCommand(L"/ignore", L"<name> [flags]", UserCmd_Ignore,
        L"Suppresses chat messages from the specified player. Flag 'p' only suppresses private chat, 'i' allows for partial match."),
    PlayerCommand(
        L"/ignoreid", L"<client-id> [p]", UserCmd_IgnoreID, L"Suppresses chat messages from the specified player. Flag 'p' only suppresses private chat."),
    PlayerCommand(L"/list", L"[name]", UserCmd_List,
        L"Lists the players who are online, with their ID, faction and ship. With a part of a name, only those with that name."),
    PlayerCommand(L"/id", L"", UserCmd_ID, L"Lists your player ID."),
    PlayerCommand(
        {L"/invite", L"/i"}, L"[name]", UserCmd_Invite, L"Sends a group invite to a player with the specified name, or target, if no name is provided."),
    PlayerCommand({L"/invite$", L"/i$"}, L"<id>", UserCmd_InviteID, L"Sends a group invite to a player with the specified ID."),
    PlayerCommand({L"/factioninvite", L"/fi"}, L"<tag>", UserCmd_FactionInvite, L"Send a group invite to online members of the specified tag."),
    PlayerCommand(L"/flhookinfo", L"", UserCmd_FLHookInfo, L"Shows the version of FLHook and the running plugins."),
    PlayerCommand(L"/nextrestart", L"", UserCmd_NextRestart, L"Shows how long it is until the server restarts."),
    PlayerCommand(L"/maildel", L"<id>", UserCmdDelMail, L"Deletes the mail with this ID."),
    PlayerCommand(L"/maildel all", L"[readonly]", UserCmdDelAllMail, L"Deletes all your mail, or with readonly all except unread mail."),
    PlayerCommand(L"/mailread", L"<id>", UserCmdReadMail, L"Shows the mail with this ID."),
    PlayerCommand(L"/maillist", L"<page> [unread]", UserCmdListMail, L"Lists the mail on this page, or with unread only mail that you have not read."),
    PlayerCommand({L"/help", L"/h", L"/?"}, L"[page/command]", UserCmd_Help, L"Lists the available commands one page at a time, or shows what a command does."),
    PlayerCommand(L"/givecash", L"<player> <amount>", UserCmdGiveCash, L"Gives credits to a player who is online."),
};

bool UserCmd_Process(ClientId client, const std::wstring& text)
{
	auto [pluginRet, pluginSkip] = CallPluginsBefore<bool>(HookedCall::FLHook__UserCommand__Process, client, text);
	if (pluginSkip)
		return pluginRet;

	const auto tables = GetPlayerCommands();
	const auto [command, nameLength] = FindCommand(tables, text);
	if (!command)
		return ListSubCommands(client, tables, text);

	std::wstring character = ToWChar(Players.GetActiveCharacterName(client));
	AddLog(LogType::UserLogCmds, LogLevel::Info, wstos(std::format(L"{}: {}", character, text)));

	try
	{
		if (const auto mistake = RunCommand(*command, text.substr(nameLength), client, nullptr); !mistake.empty())
			PrintUserCmdText(client, mistake);

		AddLog(LogType::UserLogCmds, LogLevel::Info, "finished");
	}
	catch (std::exception const& ex)
	{
		AddLog(LogType::UserLogCmds, LogLevel::Err, std::format("exception {}", ex.what()));
		PrintUserCmdText(client, L"Error: This command did not work. Please tell an admin.");
	}

	return true;
}
