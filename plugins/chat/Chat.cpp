#include "Chat.h"

namespace Plugins::Chat
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Shows a player the greeting.
	 * @param client The player.
	 */
	static void ShowGreetingBanner(int client)
	{
		for (const auto& line : global->config.greeting)
			line.Send(client);
	}

	/**
	 * @brief Called when a player selects a character. Reads their saved messages, and shows the greeting.
	 * @param charFilename The character file.
	 * @param client The player.
	 */
	static void PlayerLogin([[maybe_unused]] const std::string_view& charFilename, ClientId& client)
	{
		LoadMsgs(client);
		ShowGreetingBanner(client);
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		ForgetPlayer(client);
		global->info.erase(client);
	}

	/**
	 * @brief Called when a player leaves the server.
	 * @param client The player.
	 */
	void DisConnect(ClientId& client, const enum EFLConnection&)
	{
		ClearClientInfo(client);
	}

	/**
	 * @brief The player goes to the list of characters, and is somebody else after that.
	 * @param client The player.
	 */
	void CharacterInfoReq(ClientId& client, const bool&)
	{
		ForgetPlayer(client);
	}

	/** @brief Reads the settings, and the saved messages of the players who are online. */
	void LoadSettings()
	{
		for (const auto& p : Hk::Admin::GetPlayers())
			LoadMsgs(p.client);

		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Sends a line to all players.
	 * @param line The line.
	 */
	static void SendToAll(const MessageLine& line)
	{
		for (const ClientId client : Hk::Client::GetClients())
			line.Send(client);
	}

	/** @brief Shows the announcement and the tips when it is time for them. Is called once per second. */
	void OneSecondTimer()
	{
		const auto& config = global->config;
		static uint seconds = 0;
		seconds++;

		if (config.announcementInterval && seconds % config.announcementInterval == 0)
		{
			for (const auto& line : config.announcement)
				SendToAll(line);
		}

		if (config.tipInterval && seconds % config.tipInterval == 0 && !config.tips.empty())
			SendToAll(config.tips[seconds / config.tipInterval % config.tips.size()]);
	}

	const std::vector<Timer> timers = {{OneSecondTimer, 1}};

	/**
	 * @brief Called when a player writes something. Stops messages with swearing, and remembers who has written to whom.
	 * @param client The player who has written the message.
	 * @param msgSize The size of the message.
	 * @param rdlReader The message.
	 * @param cIdTo Who it is for.
	 */
	void SubmitChat(const ClientId& client, const unsigned long& msgSize, const void** rdlReader, const uint& cIdTo, const int&)
	{
		// Somebody joins or leaves a group
		if (cIdTo == 0x10004)
			return;

		const std::wstring message = ToLower(Hk::Message::ReadChatText(*rdlReader, msgSize));
		const bool isGroup = cIdTo == 0x10003 || message.starts_with(L"/g ") || message.starts_with(L"/group ");
		if (!isGroup && CheckSwearing(client, message))
		{
			global->returnCode = ReturnCode::SkipAll;
			return;
		}

		// Remember who sent a private message, so that the receiver can reply with /r
		if (client < 0x10000 && cIdTo > 0 && cIdTo < 0x10000)
		{
			if (const auto receiver = global->info.find(cIdTo); receiver != global->info.end())
				receiver->second.lastPmClientId = client;
		}
	}

	/**
	 * @brief Shows the time above a message if the player wants that.
	 * @param client The player who receives the message.
	 * @param msgTarget Who it is for.
	 */
	void SendChat(ClientId& client, const uint& msgTarget, const uint& /*msgSize*/, void** /*rdlReader*/)
	{
		if (global->sendingTime)
			return;

		// Somebody joins or leaves a group
		if (msgTarget == 0x10004)
			return;

		if (global->info[client].showChatTime)
		{
			// Small and gray
			global->sendingTime = true;
			Hk::Message::FMsg(
			    client, L"<TRA data=\"0xBEBEBE90\" mask=\"-1\"/><TEXT>" + XMLText(GetTimeString(FLHookConfig::i()->general.localTime)) + L"</TEXT>");
			global->sendingTime = false;
		}
	}

	/**
	 * @brief Sends a message to a system in the style that the game uses for new players.
	 * @param XMLMsg The message with its format.
	 * @param systemId The system.
	 */
	void RedText(const std::wstring& XMLMsg, uint systemId)
	{
		char szBuf[0x1000];
		uint iRet = 0;
		if (const auto err = Hk::Message::FMsgEncodeXML(XMLMsg, szBuf, sizeof(szBuf), iRet); err.has_error())
			return;

		for (const ClientId client : Hk::Client::GetClientsInSystem(systemId))
			Hk::Message::FMsgSendChat(client, szBuf, iRet);
	}

	/**
	 * @brief The command /set chattime: decides whether the time is shown above each message.
	 * @param client The player.
	 * @param bShowChatTime Whether the player wants to see the time.
	 */
	void UserCmd_SetChatTime(ClientId client, bool bShowChatTime)
	{
		Hk::Ini::SetCharacterIni(client, L"msg.chat_time", bShowChatTime ? L"true" : L"false");

		if (const auto iter = global->info.find(client); iter != global->info.end())
			iter->second.showChatTime = bShowChatTime;

		PrintUserCmdText(client, bShowChatTime ? L"You see the time above each message now." : L"You no longer see the time above the messages.");
	}

	/**
	 * @brief The command /time: shows the time of the server.
	 * @param client The player.
	 */
	void UserCmd_Time(ClientId client)
	{
		PrintUserCmdText(client, GetTimeString(FLHookConfig::i()->general.localTime));
	}

	/**
	 * @brief The command /do, for example "/do Nomad fighters detected": everybody in the system reads "Nomad fighters detected".
	 * @param client The player.
	 * @param text The text.
	 */
	void UserCmd_Do(ClientId client, const Text& text)
	{
		RedText(FLHookConfig::i()->messages.styles.deaths.Apply(text), Hk::Player::GetSystem(client).value());
	}

	/**
	 * @brief The command /me, for example "/me powers his engines": everybody in the system reads "Trent powers his engines".
	 * @param client The player.
	 * @param text The text.
	 */
	void UserCmd_Me(ClientId client, const Text& text)
	{
		UserCmd_Do(client, Text {ToWChar(Players.GetActiveCharacterName(client)) + (L" " + text)});
	}

	const std::vector commands = {
	    PlayerCommand(L"/setmsg", L"[0-9] [message]", UserCmd_SetMsg,
	        L"Saves a message under a number. Under 5, /5 sends it, /s5 sends it to the system, /l5 to players nearby, /g5 to your group, "
	        L"/t5 to your target, and /r5 to the last person who sent you a private message. /setmsg alone shows your saved messages."),
	    PartOf(L"/setmsg", PlayerCommand(L"/<0-9>", L"", UserCmd_Msg, L"Sends your saved message with this number, e.g. /5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/s<0-9>", L"", UserCmd_SMsg, L"Sends your saved message with this number to the system, e.g. /s5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/l<0-9>", L"", UserCmd_LMsg, L"Sends your saved message with this number to players nearby, e.g. /l5.")),
	    PartOf(L"/setmsg",
	        PlayerCommand(
	            L"/r<0-9>", L"", UserCmd_RMsg, L"Sends your saved message with this number to the last person who sent you a private message, e.g. /r5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/g<0-9>", L"", UserCmd_GMsg, L"Sends your saved message with this number to your group, e.g. /g5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/t<0-9>", L"", UserCmd_TMsg, L"Sends your saved message with this number to your target, e.g. /t5.")),
	    PlayerCommand({L"/target", L"/t"}, L"<message>", UserCmd_SendToLastTarget, L"Sends a private message to the player that you have targeted."),
	    PlayerCommand({L"/reply", L"/r"}, L"[message]", UserCmd_ReplyToLastPMSender,
	        L"Sends a message to the last person who sent you a private message. Without a message, it shows who that is."),
	    PlayerCommand({L"/privatemsg", L"/pm"}, L"<player> <message>", UserCmd_PrivateMsg,
	        L"Sends a message that only this player can read. If they are offline, they get it as mail."),
	    PlayerCommand({L"/factionmsg", L"/fm"}, L"<tag> <message>", UserCmd_FactionMsg, L"Sends a message to everyone who has this in their name."),
	    PlayerCommand(L"/set chattime", L"<on/off>", UserCmd_SetChatTime, L"Shows the time above each message."),
	    PlayerCommand(
	        L"/me", L"<message>", UserCmd_Me, L"Shows a text after your name to everyone in the system. For example, /me waves shows that Bob waves."),
	    PlayerCommand(L"/do", L"<message>", UserCmd_Do, L"Shows a text in red to everyone in the system."),
	    PlayerCommand(L"/time", L"", UserCmd_Time, L"Shows the time of the server."),
	};
} // namespace Plugins::Chat

using namespace Plugins::Chat;
REFL_AUTO(type(Swearing), field(words, AttrHelp("Messages with one of these words are not sent, except in groups. Small and large letters don't matter.")),
    field(banDuration, AttrHelp("How long players are banned the third time, in minutes.")),
    field(message, AttrHelp("What players nearby are told about it. %player is replaced with the name, and %time with the time.")),
    field(messageRange, AttrHelp("How far away this message is seen, in metres. 0 switches it off.")));
REFL_AUTO(type(Config), field(greeting, AttrHelp("What players see when they log in.")),
    field(tips, AttrHelp("One of these is shown to everyone from time to time, one after the other.")),
    field(tipInterval, AttrHelp("After how many seconds the next tip is shown. 0 switches it off.")),
    field(announcement, AttrHelp("All of these lines are shown to everyone from time to time, for example for an event or for the rules.")),
    field(announcementInterval, AttrHelp("After how many seconds the announcement is shown again. 0 switches it off.")),
    field(swearing, AttrHelp("What happens to players who swear.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Chat");
	pi->shortName("chat");
	pi->description("Messages for everyone: a greeting, the news that are shown regularly, and special banners. Also has private messages, texts on number "
	                "keys, the time, invitations to a group, and a filter for swear words.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::IServerImpl__SubmitChat, &SubmitChat);
	pi->emplaceHook(HookedCall::IChat__SendChat, &SendChat);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__SetTarget, &SetTarget);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterInfoReq, &CharacterInfoReq);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &PlayerLogin, HookStep::After);
}
