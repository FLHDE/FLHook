/**
 * @date Feb, 2010
 * @author Cannon (Ported by Raikkonen)
 * @defgroup Chat Chat
 * @brief Handles different types of messages, banners and faction invitations.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - setmsg <0-9> <message> - Saves a message under this number.
 * - showmsgs - Lists your saved messages.
 * - 0 to 9 - Sends the saved message with this number.
 * - s0 to s9 - Sends it to the system.
 * - l0 to l9 - Sends it to players nearby.
 * - g0 to g9 - Sends it to your group.
 * - t0 to t9 - Sends it to your target.
 * - r0 to r9 - Sends it to the last person who sent you a private message.
 * - target <message> - Send a message to previous/current target.
 * - reply <message> - Send a message to the last person to PM you.
 * - privatemsg <charname> <message> - Send private message to the specified player.
 * - privatemsg$ <clientid> <message> - Send private message to the specified client id.
 * - factionmsg <tag> <message> - Send a message to the specified faction tag.
 * - lastpm - Shows the send of the last PM received.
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
	 * @brief Load the msgs for specified client Id into memory.
	 */
	static void LoadMsgs(ClientId client)
	{
		// Load from disk the messages.
		for (int msgSlot = 0; msgSlot < NumberOfSlots; msgSlot++)
		{
			global->info[client].slots[msgSlot] = Hk::Ini::GetCharacterIniString(client, L"msg." + std::to_wstring(msgSlot));
		}

		// Chat time settings.
		global->info[client].showChatTime = Hk::Ini::GetCharacterIniBool(client, L"msg.chat_time");
	}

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

	static void SendToAll(const MessageLine& line)
	{
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
			line.Send(playerData->iOnlineId);
	}

	/** @ingroup Chat
	 * @brief Replace #t and #c tags with current target name and current ship location. Return false if tags cannot be replaced.
	 */
	static bool ReplaceMessageTags(ClientId client, const ClientInfo& clientData, std::wstring& msg)
	{
		if (msg.find(L"#t") != -1)
		{
			if (clientData.targetClientId == UINT_MAX)
			{
				PrintUserCmdText(client, L"ERR Target not available");
				return false;
			}

			const auto targetName = Hk::Client::GetCharacterNameByID(clientData.targetClientId);
			msg = ReplaceStr(msg, L"#t", targetName.value());
		}

		if (msg.find(L"#c") != -1)
		{
			const auto location = Hk::Solar::GetLocation(client, IdType::Client);
			const auto system = Hk::Player::GetSystem(client);
			if (location.has_error() || system.has_error())
			{
				PrintUserCmdText(client, L"ERR Not in space");
				return false;
			}

			msg = ReplaceStr(msg, L"#c", Hk::Math::VectorToSectorCoord(system.value(), location.value().first));
		}

		return true;
	}

	/** @ingroup Chat
	 * @brief Returns the saved message in this slot. If there is none, tells the player why and returns an empty string.
	 */
	std::wstring GetPresetMessage(ClientId client, uint slot)
	{
		if (!global->config->allowSavedMessages)
		{
			PrintUserCmdText(client, L"Set commands disabled");
			return L"";
		}

		if (slot >= NumberOfSlots)
		{
			PrintUserCmdText(client, L"The number has to be from 0 to 9.");
			return L"";
		}

		const auto iter = global->info.find(client);
		if (iter == global->info.end() || iter->second.slots[slot].empty())
		{
			PrintUserCmdText(client, std::format(L"You have no message {0}. Type /setmsg {0} followed by the message to save one.", slot));
			return L"";
		}

		// Replace the tag #t with name of the targeted player.
		std::wstring msg = iter->second.slots[slot];
		if (!ReplaceMessageTags(client, iter->second, msg))
			return L"";

		return msg;
	}

	/** @ingroup Chat
	 * @brief Clean up when a client disconnects
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->info.erase(client);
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
	 * @brief On client disconnect remove any references to this client.
	 */
	void DisConnect(ClientId& client, const enum EFLConnection)
	{
		auto iter = global->info.begin();
		while (iter != global->info.end())
		{
			if (iter->second.lastPmClientId == client)
				iter->second.lastPmClientId = UINT_MAX;
			if (iter->second.targetClientId == client)
				iter->second.targetClientId = UINT_MAX;
			++iter;
		}
		global->info.erase(client);
	}

	/** @ingroup Chat
	 * @brief On client F1 or entry to char select menu.
	 */
	void CharacterInfoReq(unsigned int client, bool)
	{
		auto iter = global->info.begin();
		while (iter != global->info.end())
		{
			if (iter->second.lastPmClientId == client)
				iter->second.lastPmClientId = UINT_MAX;
			if (iter->second.targetClientId == client)
				iter->second.targetClientId = UINT_MAX;
			++iter;
		}
	}

	/** @ingroup Chat
	 * @brief When a char selects a target and the target is a player ship then record the target's client.
	 */
	void SetTarget(const ClientId& uClientId, struct XSetTarget const& p2)
	{
		// The iSpaceId *appears* to represent a player ship Id when it is
		// targeted but this might not be the case. Also note that
		// GetClientIdByShip returns 0 on failure not -1.
		const auto targetClientId = Hk::Client::GetClientIdByShip(p2.iSpaceId);
		if (targetClientId.has_value())
		{
			const auto iter = global->info.find(uClientId);
			if (iter != global->info.end())
			{
				iter->second.targetClientId = targetClientId.value();
			}
		}
	}

	/** @ingroup Chat
	 * @brief Hook on SubmitChat. Suppresses swearing. Records the last user to PM.
	 */
	bool SubmitChat(const ClientId& client, const unsigned long& msgSize, const void** rdlReader, const uint& cIdTo, const int)
	{
		// Ignore group join/leave commands
		if (cIdTo == 0x10004)
			return false;

		const std::wstring chatMsg = ToLower(Hk::Message::ReadChatText(*rdlReader, msgSize));

		if (const bool isGroup = (cIdTo == 0x10003 || !chatMsg.find(L"/g ") || !chatMsg.find(L"/group ")); !isGroup)
		{
			// If a restricted word appears in the message take appropriate action.
			for (const auto& word : global->config->swearing.words)
			{
				if (!word.empty() && chatMsg.find(ToLower(word)) != std::wstring::npos)
				{
					PrintUserCmdText(client, L"This is an automated message.");
					PrintUserCmdText(client, L"Please do not swear or you may be sanctioned.");

					global->info[client].swearWordWarnings++;
					if (global->info[client].swearWordWarnings > 2)
					{
						const std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));
						AddLog(LogType::Kick,
						    LogLevel::Info,
						    wstos(std::format(L"Swearing tempban on {} ({}) reason='{}'",
						        charname,
						        Hk::Client::GetAccountID(Hk::Client::GetAccountByCharName(charname).value()).value(),
						        chatMsg)));

						TempBanManager::i()->AddTempBan(client,
						    global->config->swearing.banDuration,
						    std::format(L"Swearing tempban for {} minutes.", global->config->swearing.banDuration));

						if (global->config->swearing.messageRange > 0.0f)
						{
							std::wstring msg = global->config->swearing.message;
							msg = ReplaceStr(msg, L"%time", GetTimeString(FLHookConfig::i()->general.localTime));
							msg = ReplaceStr(msg, L"%player", charname);
							PrintLocalUserCmdText(client, msg, global->config->swearing.messageRange);
						}
					}
					return true;
				}
			}
		}

		/// When a private chat message is sent from one client to another record
		/// who sent the message so that the receiver can reply using the /r command
		/// */
		if (client < 0x10000 && cIdTo > 0 && cIdTo < 0x10000)
		{
			const auto iter = global->info.find(cIdTo);
			if (iter != global->info.end())
			{
				iter->second.lastPmClientId = client;
			}
		}
		return false;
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
	 * @brief When a chat message is sent to a client and this client has showchattime on insert the time on the line immediately before the chat message
	 */
	bool SendChat(ClientId& client, const uint& msgTarget, const uint& /*msgSize*/, void** /*rdlReader*/)
	{
		// Return immediately if the chat line is the time.
		if (global->sendingTime)
			return false;

		// Ignore group messages (I don't know if they ever get here
		if (msgTarget == 0x10004)
			return false;

		if (global->info[client].showChatTime)
		{
			// Send time with gray color (BEBEBE) in small text (90) above the chat
			// line.
			global->sendingTime = true;
			Hk::Message::FMsg(
			    client, L"<TRA data=\"0xBEBEBE90\" mask=\"-1\"/><TEXT>" + XMLText(GetTimeString(FLHookConfig::i()->general.localTime)) + L"</TEXT>");
			global->sendingTime = false;
		}
		return false;
	}

	/** @ingroup Chat
	 * @brief Saves a message
	 */
	void UserCmd_SetMsg(ClientId client, uint slot, const Text& msg)
	{
		if (!global->config->allowSavedMessages)
		{
			PrintUserCmdText(client, L"Set commands disabled");
			return;
		}

		if (slot >= NumberOfSlots)
		{
			PrintUserCmdText(client, L"The number has to be from 0 to 9.");
			return;
		}

		Hk::Ini::SetCharacterIni(client, L"msg." + std::to_wstring(slot), msg);

		// Update the character cache
		global->info[client].slots[slot] = msg;
		PrintUserCmdText(client, std::format(L"Saved. Type /{} to send it.", slot));
		PrintUserCmdText(
		    client, std::format(L"/s{0} sends it to the system, /l{0} to players nearby, /g{0} to your group, /t{0} to your target, /r{0} as a reply.", slot));
	}

	/** @ingroup Chat
	 * @brief Lists the saved messages
	 */
	void UserCmd_ShowMsgs(ClientId client)
	{
		if (!global->config->allowSavedMessages)
		{
			PrintUserCmdText(client, L"Set commands disabled");
			return;
		}

		bool hasMessages = false;
		if (const auto info = global->info.find(client); info != global->info.end())
		{
			for (int slot = 0; slot < NumberOfSlots; slot++)
			{
				const auto& msg = info->second.slots[slot];
				if (msg.empty())
					continue;

				PrintUserCmdText(client, std::format(L"/{} {}", slot, msg));
				hasMessages = true;
			}
		}
		if (!hasMessages)
			PrintUserCmdText(client, L"You have no saved messages. Type for example /setmsg 5 Hello, and then /5 to send it.");
	}

	/** @ingroup Chat
	 * @brief Send an message to the last person that PM'd this client.
	 */
	void UserCmd_ReplyToLastPMSender(ClientId client, const Text& msg)
	{
		const auto iter = global->info.find(client);
		if (iter == global->info.end())
		{
			// There's no way for this to happen! yeah right.
			PrintUserCmdText(client, L"ERR No message defined");
			return;
		}

		if (iter->second.lastPmClientId == UINT_MAX)
		{
			PrintUserCmdText(client, L"ERR PM sender not available");
			return;
		}

		global->info[iter->second.lastPmClientId].lastPmClientId = client;
		Hk::Message::SendPrivateChat(client, iter->second.lastPmClientId, msg);
	}

	/** @ingroup Chat
	 * @brief Shows the sender of the last PM and the last char targeted
	 */
	void UserCmd_ShowLastPMSender(ClientId client)
	{
		const auto iter = global->info.find(client);
		if (iter == global->info.end())
		{
			// There's no way for this to happen! yeah right.
			PrintUserCmdText(client, L"ERR No message defined");
			return;
		}

		std::wstring senderCharname = L"<not available>" + std::to_wstring(iter->second.lastPmClientId);
		if (iter->second.lastPmClientId != -1 && Hk::Client::IsValidClientID(iter->second.lastPmClientId))
			senderCharname = ToWChar(Players.GetActiveCharacterName(iter->second.lastPmClientId));

		std::wstring targetCharname = L"<not available>" + std::to_wstring(iter->second.targetClientId);
		if (iter->second.targetClientId != -1 && Hk::Client::IsValidClientID(iter->second.targetClientId))
			targetCharname = ToWChar(Players.GetActiveCharacterName(iter->second.targetClientId));

		PrintUserCmdText(client, L"OK sender=" + senderCharname + L" target=" + targetCharname);
	}

	/** @ingroup Chat
	 * @brief Send a message to the last/current target.
	 */
	void UserCmd_SendToLastTarget(ClientId client, const Text& msg)
	{
		const auto iter = global->info.find(client);
		if (iter == global->info.end())
		{
			// There's no way for this to happen! yeah right.
			PrintUserCmdText(client, L"ERR No message defined");
			return;
		}

		if (iter->second.targetClientId == UINT_MAX)
		{
			PrintUserCmdText(client, L"ERR PM target not available");
			return;
		}

		global->info[iter->second.targetClientId].lastPmClientId = client;
		Hk::Message::SendPrivateChat(client, iter->second.targetClientId, msg);
	}

	/** @ingroup Chat
	 * @brief Commands for the saved messages, e.g. /5, /s5 and /l5
	 */
	void UserCmd_SMsg(ClientId client, uint slot)
	{
		if (const auto msg = GetPresetMessage(client, slot); !msg.empty())
			Hk::Message::SendSystemChat(client, msg);
	}

	void UserCmd_LMsg(ClientId client, uint slot)
	{
		if (const auto msg = GetPresetMessage(client, slot); !msg.empty())
			Hk::Message::SendLocalSystemChat(client, msg);
	}

	void UserCmd_Msg(ClientId client, uint slot)
	{
		if (FLHookConfig::c()->messages.defaultLocalChat)
			UserCmd_LMsg(client, slot);
		else
			UserCmd_SMsg(client, slot);
	}

	void UserCmd_RMsg(ClientId client, uint slot)
	{
		if (const auto msg = GetPresetMessage(client, slot); !msg.empty())
			UserCmd_ReplyToLastPMSender(client, Text {msg});
	}

	void UserCmd_GMsg(ClientId client, uint slot)
	{
		if (const auto msg = GetPresetMessage(client, slot); !msg.empty())
			Hk::Message::SendGroupChat(client, msg);
	}

	void UserCmd_TMsg(ClientId client, uint slot)
	{
		if (const auto msg = GetPresetMessage(client, slot); !msg.empty())
			UserCmd_SendToLastTarget(client, Text {msg});
	}

	/** @ingroup Chat
	 * @brief Send a private message to the specified charname. If the player is offline the message will be delivery when they next login.
	 */
	void UserCmd_PrivateMsg(ClientId client, const std::wstring& targetCharname, const Text& msg)
	{
		const std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		if (!Hk::Client::GetAccountByCharName(targetCharname))
		{
			PrintUserCmdText(client, L"ERR charname does not exist");
			return;
		}

		const auto clientId = Hk::Client::GetClientIdFromCharName(targetCharname);
		if (clientId.has_error())
		{
			MailManager::MailItem item;
			item.author = wstos(charname);
			item.subject = "Private Message";
			item.body = wstos(msg);
			MailManager::i()->SendNewMail(targetCharname, item);
			MailManager::i()->SendMailNotification(targetCharname);
			PrintUserCmdText(client, L"OK message saved to mailbox");
		}
		else
		{
			global->info[clientId.value()].lastPmClientId = client;
			Hk::Message::SendPrivateChat(client, clientId.value(), msg);
		}
	}

	/** @ingroup Chat
	 * @brief Send a private message to the specified clientid.
	 */
	void UserCmd_PrivateMsgID(ClientId client, const OnlinePlayerById& target, const Text& msg)
	{
		global->info[target.client].lastPmClientId = client;
		Hk::Message::SendPrivateChat(client, target.client, msg);
	}

	/** @ingroup Chat
	 * @brief Send a message to all players with a particular prefix.
	 */
	void UserCmd_FactionMsg(ClientId client, const std::wstring& charnamePrefix, const Text& msg)
	{
		if (charnamePrefix.size() < 3)
		{
			PrintUserCmdText(client, L"ERR The tag has to be at least 3 characters long.");
			return;
		}

		std::wstring sender = ToWChar(Players.GetActiveCharacterName(client));
		bool bSenderReceived = false;
		bool bMsgSent = false;
		for (const auto& player : Hk::Admin::GetPlayers())
		{
			if (ToLower(player.character).find(ToLower(charnamePrefix)) == std::string::npos)
				continue;

			if (player.client == client)
				bSenderReceived = true;

			Hk::Message::FormatSendChat(player.client, sender, msg, L"FF7BFF");
			bMsgSent = true;
		}
		if (!bSenderReceived)
			Hk::Message::FormatSendChat(client, sender, msg, L"FF7BFF");

		if (!bMsgSent)
			PrintUserCmdText(client, L"ERR No chars found");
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

		// Send confirmation msg
		PrintUserCmdText(client, L"OK");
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
	 * @brief Me command allow players to type "/me powers his engines" which would print: "Trent powers his engines"
	 */
	void UserCmd_Me(ClientId client, const Text& text)
	{
		if (global->config->allowMe)
		{
			const std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));
			SystemId systemId = Hk::Player::GetSystem(client).value();

			// Encode message using the death message style (red text).
			RedText(FLHookConfig::i()->messages.styles.deaths.Apply(charname + L" " + text), systemId);
		}
		else
		{
			PrintUserCmdText(client, L"Command not enabled.");
		}
	}

	/** @ingroup Chat
	 * @brief Do command allow players to type "/do Nomad fighters detected" which would print: "Nomad fighters detected" in the standard red text
	 */
	void UserCmd_Do(ClientId client, const Text& text)
	{
		if (global->config->allowDo)
		{
			SystemId systemId = Hk::Player::GetSystem(client).value();

			// Encode message using the death message style (red text).
			RedText(FLHookConfig::i()->messages.styles.deaths.Apply(text), systemId);
		}
		else
		{
			PrintUserCmdText(client, L"Command not enabled.");
		}
	}

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/setmsg", L"<0-9> <message>", UserCmd_SetMsg,
	        L"Saves a message under a number. Under 5, /5 sends it, /s5 sends it to the system, /l5 to players nearby, /g5 to your group, "
	        L"/t5 to your target, and /r5 to the last person who sent you a private message."),
	    PlayerCommand(L"/showmsgs", L"", UserCmd_ShowMsgs, L"Lists your saved messages, and what to type to send them."),
	    PlayerCommand(L"/<0-9>", L"", UserCmd_Msg, L"Sends your saved message with this number, e.g. /5."),
	    PlayerCommand(L"/s<0-9>", L"", UserCmd_SMsg, L"Sends your saved message with this number to the system, e.g. /s5."),
	    PlayerCommand(L"/l<0-9>", L"", UserCmd_LMsg, L"Sends your saved message with this number to players nearby, e.g. /l5."),
	    PlayerCommand(L"/r<0-9>", L"", UserCmd_RMsg, L"Sends your saved message with this number to the last person who sent you a private message, e.g. /r5."),
	    PlayerCommand(L"/g<0-9>", L"", UserCmd_GMsg, L"Sends your saved message with this number to your group, e.g. /g5."),
	    PlayerCommand(L"/t<0-9>", L"", UserCmd_TMsg, L"Sends your saved message with this number to your target, e.g. /t5."),
	    PlayerCommand({L"/target", L"/t"}, L"<message>", UserCmd_SendToLastTarget, L"Send a message to previous/current target."),
	    PlayerCommand({L"/reply", L"/r"}, L"<message>", UserCmd_ReplyToLastPMSender, L"Send a message to the last person to PM you."),
	    PlayerCommand({L"/privatemsg$", L"/pm$"}, L"<clientid> <message>", UserCmd_PrivateMsgID, L"Send private message to the specified client id."),
	    PlayerCommand({L"/privatemsg", L"/pm"}, L"<charname> <message>", UserCmd_PrivateMsg, L"Send private message to the specified character name."),
	    PlayerCommand({L"/factionmsg", L"/fm"}, L"<tag> <message>", UserCmd_FactionMsg, L"Send a message to the specified faction tag."),
	    PlayerCommand(L"/lastpm", L"", UserCmd_ShowLastPMSender, L"Shows the sender of the last PM received."),
	    PlayerCommand(L"/set chattime", L"<on/off>", UserCmd_SetChatTime, L"Enable time stamps on chat."),
	    PlayerCommand(L"/me", L"<message>", UserCmd_Me, L"Prints your name plus other text to system. Eg, /me thinks would say Bob thinks in system chat."),
	    PlayerCommand(L"/do", L"<message>", UserCmd_Do, L"Prints red text to system chat."),
	    PlayerCommand(L"/time", L"", UserCmd_Time, L"Prints the current server time."),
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
    field(allowMe, AttrHelp("Lets players use /me, for example \"/me waves\" for \"Trent waves\".")),
    field(allowDo, AttrHelp("Lets players use /do to describe something, for example \"/do Nomads appear\".")),
    field(allowSavedMessages, AttrHelp("Lets players save messages with /setmsg, and send them with short commands such as /1.")),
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
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &PlayerLogin, HookStep::After);
}
