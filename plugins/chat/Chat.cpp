#include "Chat.hpp"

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
	 * @brief Called when a player selects a character. Reads their saved messages, and shows the greeting, except after a death.
	 * @param characterFileName The character file.
	 * @param client The player.
	 */
	static void PlayerLogin([[maybe_unused]] const std::string& characterFileName, ClientId& client)
	{
		LoadMsgs(client);
		if (!::ClientInfo[client].isRespawning)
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
	 * @brief Called before a player selects a character. With another one they are somebody else, but not if they have the same one again after a death.
	 * @param characterFileName The character file.
	 * @param client The player.
	 */
	void BeforeCharacterSelect(const std::string& characterFileName, ClientId& client)
	{
		if (characterFileName != Players[client].charFile.szCharFilename)
			ForgetPlayer(client);
	}

	/** @brief Reads the settings, and the saved messages of the players who are online. */
	void LoadSettings()
	{
		for (const auto& player : Hk::Admin::GetPlayers())
			LoadMsgs(player.client);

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
	 * @param size The size of the message.
	 * @param rdlReader The message.
	 * @param toId Who it is for.
	 */
	void SubmitChat(const ClientId& client, const unsigned long& size, const void** rdlReader, const uint& toId, const int&)
	{
		// Somebody joins or leaves a group
		if (toId == 0x10004)
			return;

		const std::wstring message = ToLower(Hk::Message::ReadChatText(*rdlReader, size));
		const bool isGroup = toId == 0x10003 || message.starts_with(L"/g ") || message.starts_with(L"/group ");
		if (!isGroup && CheckSwearing(client, message))
		{
			global->returnCode = ReturnCode::SkipAll;
			return;
		}

		// Remember who sent a private message, so that the receiver can reply with /r
		if (client < 0x10000 && toId > 0 && toId < 0x10000)
		{
			if (const auto receiver = global->info.find(toId); receiver != global->info.end())
				receiver->second.lastSenderId = client;
		}
	}

	/**
	 * @brief Shows the time above a message if the player wants that.
	 * @param client The player who receives the message.
	 * @param toId Who it is for.
	 */
	void SendChat(ClientId& client, const uint& toId, const uint& /*size*/, void** /*rdlReader*/)
	{
		if (global->sendingTime)
			return;

		// Somebody joins or leaves a group
		if (toId == 0x10004)
			return;

		if (global->info[client].showChatTime)
		{
			// Small and gray
			global->sendingTime = true;
			Hk::Message::FMsg(
			    client, L"<TRA data=\"0xBEBEBE90\" mask=\"-1\"/><TEXT>" + XMLText(GetTimeString(FLHookConfig::Get()->general.localTime)) + L"</TEXT>");
			global->sendingTime = false;
		}
	}

	/**
	 * @brief Sends a message to a system in the style that the game uses for new players.
	 * @param xml The message with its format.
	 * @param systemId The system.
	 */
	void RedText(const std::wstring& xml, uint systemId)
	{
		char buffer[0x1000];
		uint usedSize = 0;
		if (const auto err = Hk::Message::FMsgEncodeXML(xml, buffer, sizeof(buffer), usedSize); err.has_error())
			return;

		for (const ClientId client : Hk::Client::GetClientsInSystem(systemId))
			Hk::Message::FMsgSendChat(client, buffer, usedSize);
	}

	/**
	 * @brief The command /set chattime: decides whether the time is shown above each message.
	 * @param client The player.
	 * @param showChatTime Whether the player wants to see the time.
	 */
	void UserCmdSetChatTime(ClientId client, bool showChatTime)
	{
		Hk::Ini::SetCharacterIni(client, L"msg.chat_time", showChatTime ? L"true" : L"false");

		if (const auto iter = global->info.find(client); iter != global->info.end())
			iter->second.showChatTime = showChatTime;

		PrintUserCmdText(client, showChatTime ? L"You see the time above each message now." : L"You no longer see the time above the messages.");
	}

	/**
	 * @brief The command /time: shows the time of the server.
	 * @param client The player.
	 */
	void UserCmdTime(ClientId client)
	{
		PrintUserCmdText(client, GetTimeString(FLHookConfig::Get()->general.localTime));
	}

	/**
	 * @brief The command /do, for example "/do Nomad fighters detected": everybody in the system reads "Nomad fighters detected".
	 * @param client The player.
	 * @param text The text.
	 */
	void UserCmdDo(ClientId client, const Text& text)
	{
		if (const auto system = Hk::Player::GetSystem(client); !HasFailed(client, system))
			RedText(FLHookConfig::Get()->messages.styles.deaths.Apply(text), system.value());
	}

	/**
	 * @brief The command /me, for example "/me powers his engines": everybody in the system reads "Trent powers his engines".
	 * @param client The player.
	 * @param text The text.
	 */
	void UserCmdMe(ClientId client, const Text& text)
	{
		UserCmdDo(client, Text {ToWChar(Players.GetActiveCharacterName(client)) + (L" " + text)});
	}

	const std::vector commands = {
	    PlayerCommand(L"/setmsg", L"[0-9] [message]", UserCmdSetMsg,
	        L"Saves a message under a number. Under 5, /5 sends it, /s5 sends it to the system, /l5 to players nearby, /u5 to everyone, /g5 to your group, "
	        L"/t5 to your target, and /r5 to the last person who sent you a private message. /setmsg alone shows your saved messages."),
	    PartOf(L"/setmsg", PlayerCommand(L"/<0-9>", L"", UserCmdMsg, L"Sends your saved message with this number, e.g. /5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/s<0-9>", L"", UserCmdSMsg, L"Sends your saved message with this number to the system, e.g. /s5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/l<0-9>", L"", UserCmdLMsg, L"Sends your saved message with this number to players nearby, e.g. /l5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/u<0-9>", L"", UserCmdUMsg, L"Sends your saved message with this number to everyone on the server, e.g. /u5.")),
	    PartOf(L"/setmsg",
	        PlayerCommand(
	            L"/r<0-9>", L"", UserCmdRMsg, L"Sends your saved message with this number to the last person who sent you a private message, e.g. /r5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/g<0-9>", L"", UserCmdGMsg, L"Sends your saved message with this number to your group, e.g. /g5.")),
	    PartOf(L"/setmsg", PlayerCommand(L"/t<0-9>", L"", UserCmdTMsg, L"Sends your saved message with this number to your target, e.g. /t5.")),
	    PlayerCommand({L"/target", L"/t"}, L"<message>", UserCmdSendToLastTarget, L"Sends a private message to the player that you have targeted."),
	    PlayerCommand({L"/reply", L"/r"}, L"[message]", UserCmdReplyToLastPMSender,
	        L"Sends a message to the last person who sent you a private message. Without a message, it shows who that is."),
	    PlayerCommand({L"/privatemsg", L"/pm"}, L"<player> <message>", UserCmdPrivateMsg,
	        L"Sends a message that only this player can read. If they are offline, they get it as mail."),
	    PlayerCommand({L"/factionmsg", L"/fm"}, L"<tag> <message>", UserCmdFactionMsg, L"Sends a message to everyone who has this in their name."),
	    PlayerCommand(L"/set chattime", L"<on/off>", UserCmdSetChatTime, L"Shows the time above each message."),
	    PlayerCommand(L"/me", L"<message>", UserCmdMe, L"Shows a text after your name to everyone in the system. For example, /me waves shows that Bob waves."),
	    PlayerCommand(L"/do", L"<message>", UserCmdDo, L"Shows a text in red to everyone in the system."),
	    PlayerCommand(L"/time", L"", UserCmdTime, L"Shows the time of the server."),
	};
} // namespace Plugins::Chat

using namespace Plugins::Chat;

DefaultDllMainSettings(LoadSettings);

DescribePlugin("Chat", "chat",
    "Messages for everyone: a greeting, the news that are shown regularly, and special banners. Also has private messages, texts on number "
    "keys, the time, invitations to a group, and a filter for swear words.");

/**
 * @brief Tells FLHook about the plugin: its settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(IServerImpl__SubmitChat, &SubmitChat);
	info->AddHook(IChat__SendChat, &SendChat);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__SetTarget, &SetTarget);
	info->AddHook(IServerImpl__DisConnect, &DisConnect);
	info->AddHook(IServerImpl__CharacterSelect, &BeforeCharacterSelect);
	info->AddHook(FLHook__ClearClientInfo, &ClearClientInfo, After);
	info->AddHook(IServerImpl__CharacterSelect, &PlayerLogin, After, 1); // the greeting comes before the messages of other plugins
}
