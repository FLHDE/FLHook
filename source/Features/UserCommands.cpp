#include "Global.hpp"
#include "Features/Commands.hpp"
#include "Features/ShutdownTimer.hpp"

#include <ranges>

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
		PrintUserCmdText(client, L"This server shows no messages about deaths.");
		return;
	}

	const auto dieMsg = static_cast<DIEMSGTYPE>(shown);

	// save to ini
	const std::string scUserFile = GetUserFile(client);
	IniWrite(scUserFile, "settings", "DieMsg", std::to_string(dieMsg));

	// save in ClientInfo
	ClientInfo[client].dieMsg = dieMsg;

	PrintUserCmdText(client, L"Saved.");
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

enum class DeathMessageSize
{
	Small = CS_SMALL,
	Default = CS_DEFAULT,
};

static void UserCmd_SetDieMsgSize(ClientId client, DeathMessageSize size)
{
	const auto dieMsgSize = static_cast<CHATSIZE>(size);

	// save to ini
	const std::string scUserFile = GetUserFile(client);
	IniWrite(scUserFile, "Settings", "DieMsgSize", std::to_string(dieMsgSize));

	// save in ClientInfo
	ClientInfo[client].dieMsgSize = dieMsgSize;

	PrintUserCmdText(client, L"Saved.");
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
	const auto chatSize = static_cast<CHATSIZE>(size);
	const auto chatStyle = static_cast<CHATSTYLE>(style);

	// save to ini
	const std::string scUserFile = GetUserFile(client);
	IniWrite(scUserFile, "settings", "ChatSize", std::to_string(chatSize));
	IniWrite(scUserFile, "settings", "ChatStyle", std::to_string(chatStyle));

	// save in ClientInfo
	ClientInfo[client].chatSize = chatSize;
	ClientInfo[client].chatStyle = chatStyle;

	PrintUserCmdText(client, L"Saved.");
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void SaveIgnoreList(ClientId client)
{
	const std::string file = GetUserFile(client);
	IniDelSection(file, "IgnoreList");
	int number = 1;
	for (const auto& [name, flags] : ClientInfo[client].lstIgnore)
		IniWriteW(file, "IgnoreList", std::to_string(number++), name + L" " + flags);
}

static std::wstring DescribeIgnored(const IGNORE_INFO& ignored)
{
	const bool isTag = ignored.wscFlags.find(L'i') != std::wstring::npos;
	const bool onlyPrivate = ignored.wscFlags.find(L'p') != std::wstring::npos;
	return (isTag ? L"everyone with " + ignored.character + L" in their name" : ignored.character) + (onlyPrivate ? L" (only private messages)" : L"");
}

static void ShowIgnored(ClientId client)
{
	const auto& list = ClientInfo[client].lstIgnore;
	if (list.empty())
	{
		PrintUserCmdText(client, L"You ignore nobody. Type /ignore <player> to no longer see what someone writes.");
		return;
	}

	PrintUserCmdText(client, L"You ignore:");
	int number = 1;
	for (const auto& ignored : list)
		PrintUserCmdText(client, std::format(L"{} = {}", number++, DescribeIgnored(ignored)));
	PrintUserCmdText(client, L"Type /unignore and a number to read them again.");
}

enum class IgnoredMessages
{
	Private,
};

static void AddToIgnoreList(ClientId client, const std::wstring& name, const std::wstring& flags)
{
	constexpr size_t MAXIMUM = 100; // so that nobody can fill the disk

	auto& list = ClientInfo[client].lstIgnore;
	if (list.size() >= MAXIMUM)
	{
		PrintUserCmdText(client, L"You already ignore too many players. Type /ignore to see them, and /unignore to remove one.");
		return;
	}

	std::erase_if(list, [&name](const IGNORE_INFO& ignored) { return ToLower(ignored.character) == ToLower(name); });
	list.push_back({name, flags});
	SaveIgnoreList(client);
	PrintUserCmdText(client, std::format(L"You now ignore {}.", DescribeIgnored(list.back())));
}

static void UserCmd_Ignore(ClientId client, const std::optional<CharacterName>& player, std::optional<IgnoredMessages> onlyPrivate)
{
	if (!player)
		ShowIgnored(client);
	else if (!Hk::Client::GetAccountByCharName(*player))
		PrintUserCmdText(client, std::format(L"There is no player {}.", *player));
	else
		AddToIgnoreList(client, *player, onlyPrivate ? L"p" : L"");
}

static void UserCmd_IgnoreTag(ClientId client, const std::wstring& tag, std::optional<IgnoredMessages> onlyPrivate)
{
	AddToIgnoreList(client, tag, onlyPrivate ? L"pi" : L"i");
}

static void UserCmd_Unignore(ClientId client, uint number)
{
	auto& list = ClientInfo[client].lstIgnore;
	if (number < 1 || number > list.size())
	{
		PrintUserCmdText(client, std::format(L"There is no number {} in your list. Type /ignore to see it.", number));
		return;
	}

	const auto ignored = std::next(list.begin(), number - 1);
	PrintUserCmdText(client, std::format(L"You no longer ignore {}.", DescribeIgnored(*ignored)));
	list.erase(ignored);
	SaveIgnoreList(client);
}

static void UserCmd_UnignoreAll(ClientId client)
{
	ClientInfo[client].lstIgnore.clear();
	SaveIgnoreList(client);
	PrintUserCmdText(client, L"You ignore nobody now.");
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
	PrintUserCmdText(client, std::format(L"Your ID is {}.", client));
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
		PrintUserCmdText(client, L"This did not work.");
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
		PrintUserCmdText(client, L"Target the player that you want to invite, or type /invite <player>.");
		return;
	}

	Invite_Player(client, Hk::Client::GetCharacterNameByID(target.value()).value());
}

static void UserCmd_FactionInvite(ClientId client, const std::wstring& tag)
{
	if (tag.size() < 3)
	{
		PrintUserCmdText(client, L"The tag has to have at least 3 characters.");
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
		PrintUserCmdText(client, L"Nobody else who is online has this in their name.");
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

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ListMail(ClientId client, uint page, bool onlyUnread)
{
	const auto mail = MailManager::i()->GetMail(client, onlyUnread, static_cast<int>(std::max(page, 1u)));
	if (mail.has_error())
	{
		PrintUserCmdText(client, stows(mail.error()));
		return;
	}

	if (mail.value().empty())
	{
		PrintUserCmdText(client, page > 1 ? std::format(L"There is no page {}.", page) : onlyUnread ? L"You have no unread mail." : L"You have no mail.");
		return;
	}

	for (const auto& item : mail.value())
	{
		PrintUserCmdText(client,
		    stows(
		        std::format("{} = {} from {}, {:%F %R}{}", item.id, item.subject, item.author, UnixToSysTime(item.timestamp), item.unread ? " (unread)" : "")));
	}
	PrintUserCmdText(client, L"Type /mail read and a number to read one.");
}

static void UserCmd_Mail(ClientId client, std::optional<uint> page)
{
	ListMail(client, page.value_or(1), false);
}

static void UserCmd_UnreadMail(ClientId client, std::optional<uint> page)
{
	ListMail(client, page.value_or(1), true);
}

static void UserCmd_ReadMail(ClientId client, uint number)
{
	const auto mail = MailManager::i()->GetMailById(client, number);
	if (mail.has_error())
	{
		PrintUserCmdText(client, stows(mail.error()));
		return;
	}

	const auto& item = mail.value();
	PrintUserCmdText(client, std::format(L"From: {}", stows(item.author)));
	PrintUserCmdText(client, std::format(L"Subject: {}", stows(item.subject)));
	PrintUserCmdText(client, std::format(L"Date: {:%F %R}", UnixToSysTime(item.timestamp)));
	PrintUserCmdText(client, stows(item.body));
}

static void UserCmd_DeleteMail(ClientId client, uint number)
{
	const auto result = MailManager::i()->DeleteMail(client, number);
	PrintUserCmdText(client, result.has_error() ? stows(result.error()) : std::format(L"Mail {} is deleted.", number));
}

static void DeleteAllMail(ClientId client, bool onlyRead)
{
	const auto count = MailManager::i()->PurgeAllMail(client, onlyRead);
	PrintUserCmdText(client, count.has_error() ? stows(count.error()) : std::format(L"{} mail deleted.", count.value()));
}

static void UserCmd_DeleteAllMail(ClientId client)
{
	DeleteAllMail(client, false);
}

static void UserCmd_DeleteReadMail(ClientId client)
{
	DeleteAllMail(client, true);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void UserCmdGiveCash(ClientId client, const OnlinePlayer& target, Credits cash)
{
	const auto clientCash = Hk::Player::GetCash(client);

	if (client == target.client)
	{
		PrintUserCmdText(client, L"You can't give credits to yourself.");
		return;
	}

	if (clientCash.has_error())
	{
		PrintUserCmdText(client, Hk::Err::ErrGetText(clientCash.error()));
		return;
	}

	if (cash == 0)
	{
		PrintUserCmdText(client, L"The amount has to be more than 0.");
		return;
	}

	if (clientCash.value() < cash)
	{
		PrintUserCmdText(client, std::format(L"You only have {} credits.", ToMoneyStr(clientCash.value())));
		return;
	}

	if (ClientInfo[client].iTradePartner || ClientInfo[target.client].iTradePartner)
	{
		PrintUserCmdText(client, L"You can't give credits while one of you is trading.");
		return;
	}

	// When the server saves a docked player, it runs the same checks. If they fail, it kicks the player without saving, so a sender
	// who isn't checked before would get the cash back that the target has already received.
	for (const uint player : {static_cast<uint>(client), target.client})
	{
		if (Hk::Player::AntiCheat(player).has_error())
		{
			PrintUserCmdText(client, L"This did not work, so you still have your credits.");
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
static bool ListSubCommands(ClientId client, const CommandList& allCommands, const std::wstring& text)
{
	const auto commands = FindSubCommands(allCommands, text);
	for (const auto* command : commands)
		PrintUserCmdText(client, std::format(L"{} - {}", command->Syntax(), command->description));

	return !commands.empty();
}

static void UserCmd_Help(ClientId client, const std::optional<Text>& pageOrCommand)
{
	constexpr uint commandsPerPage = 10;

	const auto allCommands = GetPlayerCommands();
	const std::wstring arg = ToLower(Trim<std::wstring>(pageOrCommand.value_or(Text {})));

	if (arg.find_first_not_of(L"0123456789") != std::wstring::npos)
	{
		const auto text = arg.starts_with(L'/') ? arg : L"/" + arg;
		if (const auto* command = FindCommand(allCommands, text).command)
		{
			PrintUserCmdText(client, command->Syntax());
			PrintUserCmdText(client, command->description);
			for (const auto& shortcut : command->names | std::views::drop(1))
				PrintUserCmdText(client, std::format(L"Shortcut: {}", shortcut));
			if (std::ranges::find(command->arguments, ArgumentInfo::Kind::Player, &ArgumentInfo::kind) != command->arguments.end())
				PrintUserCmdText(client, L"For a player, type the name, a part of it, the ID that /list shows, or target for the one that you have targeted.");
			if (command->names.front().find(L' ') == std::wstring::npos)
				ListSubCommands(client, allCommands, command->names.front());
		}
		else if (!ListSubCommands(client, allCommands, text))
			PrintUserCmdText(client, std::format(L"There is no command {}. Type /help to see all commands.", text));
		return;
	}

	// Sorted by name. If two commands share a name, only the first of them will ever run, so we don't list the other one.
	std::map<std::wstring, const Command*> commands;
	for (const auto* command : allCommands)
	{
		if (command->partOf.empty())
			commands.try_emplace(command->names.front(), command);
	}

	const uint pageCount = (commands.size() + commandsPerPage - 1) / commandsPerPage;
	const uint page = arg.empty() ? 1 : ToUInt(arg);
	if (page < 1 || page > pageCount)
	{
		PrintUserCmdText(client, std::format(L"There is no page {}. The last one is {}.", arg, pageCount));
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
    PlayerCommand(L"/ignore", L"[player] [private]", UserCmd_Ignore,
        L"Hides what a player writes, or only their private messages. Without a player, it shows whom you ignore."),
    PlayerCommand(L"/ignore tag", L"<tag> [private]", UserCmd_IgnoreTag, L"Hides what everyone writes who has this in their name."),
    PlayerCommand(L"/unignore", L"<number>", UserCmd_Unignore, L"Shows again what a player writes. The number is the one that /ignore shows."),
    PlayerCommand(L"/unignore all", L"", UserCmd_UnignoreAll, L"Shows again what all players write."),
    PlayerCommand(L"/list", L"[name]", UserCmd_List,
        L"Lists the players who are online, with their ID, faction and ship. With a part of a name, only those with that name."),
    PlayerCommand(L"/id", L"", UserCmd_ID, L"Shows your ID. Others can type it instead of your name."),
    PlayerCommand({L"/invite", L"/i"}, L"[player]", UserCmd_Invite, L"Invites a player to your group. Without a name, it is the one that you have targeted."),
    PlayerCommand({L"/factioninvite", L"/fi"}, L"<tag>", UserCmd_FactionInvite, L"Invites everyone who has this in their name to your group."),
    PlayerCommand(L"/flhookinfo", L"", UserCmd_FLHookInfo, L"Shows the version of FLHook and the running plugins."),
    PlayerCommand(L"/nextrestart", L"", UserCmd_NextRestart, L"Shows how long it is until the server restarts."),
    PlayerCommand(L"/mail", L"[page]", UserCmd_Mail, L"Lists your mail, with the newest first."),
    PlayerCommand(L"/mail unread", L"[page]", UserCmd_UnreadMail, L"Lists the mail that you have not read yet."),
    PlayerCommand(L"/mail read", L"<number>", UserCmd_ReadMail, L"Shows a mail. The number is the one that /mail shows."),
    PlayerCommand(L"/mail delete", L"<number>", UserCmd_DeleteMail, L"Deletes a mail."),
    PlayerCommand(L"/mail delete read", L"", UserCmd_DeleteReadMail, L"Deletes all mail that you have read."),
    PlayerCommand(L"/mail delete all", L"", UserCmd_DeleteAllMail, L"Deletes all mail, also what you have not read."),
    PlayerCommand({L"/help", L"/h", L"/?"}, L"[page/command]", UserCmd_Help, L"Lists the available commands one page at a time, or shows what a command does."),
    CannotBeUndone(PlayerCommand(L"/givecash", L"<player> <amount>", UserCmdGiveCash, L"Gives credits to a player who is online.")),
};

bool UserCmd_Process(ClientId client, const std::wstring& text)
{
	auto [pluginRet, pluginSkip] = CallPluginsBefore<bool>(HookedCall::FLHook__UserCommand__Process, client, text);
	if (pluginSkip)
		return pluginRet;

	const auto commands = GetPlayerCommands();
	const auto [command, nameLength] = FindCommand(commands, text);
	if (!command)
		return ListSubCommands(client, commands, text);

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
		PrintUserCmdText(client, L"This command did not work. Please tell an admin.");
	}

	return true;
}
