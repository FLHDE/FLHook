/**
 * @date Feb, 2010
 * @author Cannon (Ported by Raikkonen)
 * @defgroup Chat Chat
 * @brief Handles different types of messages, banners and faction invitations.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - setmsg [0-9] [message] - Saves a message under this number, or lists your saved messages.
 * - 0 to 9 - Sends the saved message with this number.
 * - s0 to s9 - Sends it to the system.
 * - l0 to l9 - Sends it to players nearby.
 * - g0 to g9 - Sends it to your group.
 * - t0 to t9 - Sends it to your target.
 * - r0 to r9 - Sends it to the last person who sent you a private message.
 * - target <message> - Send a message to previous/current target.
 * - reply [message] - Send a message to the last person to PM you, or show who that is.
 * - privatemsg <player> <message> - Send private message to the specified player.
 * - factionmsg <tag> <message> - Send a message to the specified faction tag.
 * - set chattime <on/off> - Enable time stamps on chat.
 * - me - Prints your name plus other text to system. Eg, /me thinks would say Bob thinks in system chat.
 * - do - Prints red text to system chat.
 * - time - Prints the current server time.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * - Mail
 * - Tempban
 */

#include "Chat.h"

namespace Plugins::Chat
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup Chat
	 * @brief Show the greeting banner to the specified player.
	 */
	static void ShowGreetingBanner(int client)
	{
		for (const auto& line : global->config->greeting)
			line.Send(client);
	}

	/** @ingroup Chat
	 * @brief Load the custom message templates and show the greeting banner to the specified player.
	 */
	static void PlayerLogin([[maybe_unused]] const std::string_view& charFilename, ClientId& client)
	{
		LoadMsgs(client);
		ShowGreetingBanner(client);
	}

	void ClearClientInfo(ClientId& client)
	{
		ForgetPlayer(client);
		global->info.erase(client);
	}

	void DisConnect(ClientId& client, const enum EFLConnection)
	{
		ClearClientInfo(client);
	}

	/** @ingroup Chat
	 * @brief The player goes to the list of characters, and is somebody else after that.
	 */
	void CharacterInfoReq(ClientId& client, const bool&)
	{
		ForgetPlayer(client);
	}

	/** @ingroup Chat
	 * @brief This function is called when the admin command rehash is called and when the module is loaded.
	 */
	void LoadSettings()
	{
		// For every active player load their msg settings.
		for (const auto& p : Hk::Admin::GetPlayers())
			LoadMsgs(p.client);

		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);
	}

	static void SendToAll(const MessageLine& line)
	{
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
			line.Send(playerData->iOnlineId);
	}

	/** @ingroup Chat
	 * @brief On this timer display banners
	 */
	void OneSecondTimer()
	{
		const auto& config = *global->config;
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

	/** @ingroup Chat
	 * @brief Hook on SubmitChat. Suppresses swearing. Records the last user to PM.
	 */
	void SubmitChat(const ClientId& client, const unsigned long& msgSize, const void** rdlReader, const uint& cIdTo, const int)
	{
		// Ignore group join/leave commands
		if (cIdTo == 0x10004)
			return;

		const std::wstring message = ToLower(Hk::Message::ReadChatText(*rdlReader, msgSize));
		const bool isGroup = cIdTo == 0x10003 || message.starts_with(L"/g ") || message.starts_with(L"/group ");
		if (!isGroup && CheckSwearing(client, message))
		{
			global->returncode = ReturnCode::SkipAll;
			return;
		}

		// Remember who sent a private message, so that the receiver can reply with /r
		if (client < 0x10000 && cIdTo > 0 && cIdTo < 0x10000)
		{
			if (const auto receiver = global->info.find(cIdTo); receiver != global->info.end())
				receiver->second.lastPmClientId = client;
		}
	}

	/** @ingroup Chat
	 * @brief When a chat message is sent to a client and this client has showchattime on insert the time on the line immediately before the chat message
	 */
	void SendChat(ClientId& client, const uint& msgTarget, const uint& /*msgSize*/, void** /*rdlReader*/)
	{
		// Return immediately if the chat line is the time.
		if (global->sendingTime)
			return;

		// Ignore group messages (I don't know if they ever get here
		if (msgTarget == 0x10004)
			return;

		if (global->info[client].showChatTime)
		{
			// Send time with gray color (BEBEBE) in small text (90) above the chat
			// line.
			global->sendingTime = true;
			Hk::Message::FMsg(
			    client, L"<TRA data=\"0xBEBEBE90\" mask=\"-1\"/><TEXT>" + XMLText(GetTimeString(FLHookConfig::i()->general.localTime)) + L"</TEXT>");
			global->sendingTime = false;
		}
	}

	/** @ingroup Chat
	 * @brief Prints RedText in the style of New Player messages.
	 */
	void RedText(const std::wstring& XMLMsg, uint systemId)
	{
		char szBuf[0x1000];
		uint iRet = 0;
		if (const auto err = Hk::Message::FMsgEncodeXML(XMLMsg, szBuf, sizeof(szBuf), iRet); err.has_error())
			return;

		// Send to all players in system
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;

			if (Hk::Player::GetSystem(client) == systemId)
				Hk::Message::FMsgSendChat(client, szBuf, iRet);
		}
	}

	/** @ingroup Chat
	 * @brief User command for enabling the chat timestamps.
	 */
	void UserCmd_SetChatTime(ClientId client, bool bShowChatTime)
	{
		Hk::Ini::SetCharacterIni(client, L"msg.chat_time", bShowChatTime ? L"true" : L"false");

		// Update the client cache.
		if (const auto iter = global->info.find(client); iter != global->info.end())
			iter->second.showChatTime = bShowChatTime;

		PrintUserCmdText(client, bShowChatTime ? L"You see the time above each message now." : L"You no longer see the time above the messages.");
	}

	/** @ingroup Chat
	 * @brief Prints the current server time.
	 */
	void UserCmd_Time(ClientId client)
	{
		// Send time with gray color (BEBEBE) in small text (90) above the chat line.
		PrintUserCmdText(client, GetTimeString(FLHookConfig::i()->general.localTime));
	}

	/** @ingroup Chat
	 * @brief Do command allow players to type "/do Nomad fighters detected" which would print: "Nomad fighters detected" in the standard red text
	 */
	void UserCmd_Do(ClientId client, const Text& text)
	{
		// Encode message using the death message style (red text).
		RedText(FLHookConfig::i()->messages.styles.deaths.Apply(text), Hk::Player::GetSystem(client).value());
	}

	/** @ingroup Chat
	 * @brief Me command allow players to type "/me powers his engines" which would print: "Trent powers his engines"
	 */
	void UserCmd_Me(ClientId client, const Text& text)
	{
		UserCmd_Do(client, Text {ToWChar(Players.GetActiveCharacterName(client)) + (L" " + text)});
	}

	// Client command processing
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

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Chat");
	pi->shortName("chat");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__SubmitChat, &SubmitChat);
	pi->emplaceHook(HookedCall::IChat__SendChat, &SendChat);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__SetTarget, &SetTarget);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterInfoReq, &CharacterInfoReq);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &PlayerLogin, HookStep::After);
}
