/**
 * @date Feb, 2010
 * @author Cannon (Ported by Raikkonen)
 * @defgroup Chat Chat
 * @brief Handles different types of messages, banners and faction invitations.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - setmsg <slot> <message> - Sets a preset message.
 * - showmsgs - Show your preset messages.
 * - {0-9} - Send preset message from slot 0-9.
 * - s{0-9} - Send preset message to system chat from slot 0-9.
 * - l{0-9} - Send preset message to local chat from slot 0-9.
 * - g{0-9} - Send preset message to group chat from slot 0-9.
 * - t{0-9} - Send preset message to last target from slot 0-9.
 * - r{0-9} - Reply to the last person to PM you with the preset message from slot 0-9.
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
 * @paragraph configuration Configuration
 * @code
 * {
 *     "CustomHelp": false,
 *     "DisconnectSwearingInSpaceMsg": "%player has been kicked for swearing",
 *     "DisconnectSwearingInSpaceRange": 5000.0,
 *     "EnableDo": true,
 *     "EnableMe": true,
 *     "EnableSetMessage": false,
 *     "GreetingBannerLines": ["<TRA data="0xDA70D608" mask="-1"/><TEXT>Welcome to the server.</TEXT>"],
 *     "SpecialBannerLines": ["<TRA data="0x40B60000" mask="-1"/><TEXT>This is a special banner.</TEXT>"],
 *     "SpecialBannerTimeout": 5,
 *     "StandardBannerLines": ["<TRA data="0x40B60000" mask="-1"/><TEXT>Here is a standard banner.</TEXT>"],
 *     "StandardBannerTimeout": 60,
 *     "SuppressMistypedCommands": true,
 *     "SwearWords": [""]
 * }
 * @endcode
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
		for (const auto& line : global->config->greetingBannerLines)
		{
			if (line.starts_with(L"<TRA"))
				Hk::Message::FMsg(client, line);
			else
				PrintUserCmdText(client, line);
		}
	}

	/** @ingroup Chat
	 * @brief Load the custom message templates and show the greeting banner to the specified player.
	 */
	static void PlayerLogin([[maybe_unused]] const std::string_view& charFilename, ClientId& client)
	{
		LoadMsgs(client);
		ShowGreetingBanner(client);
	}

	/** @ingroup Chat
	 * @brief Show the special banner to all players.
	 */
	static void ShowSpecialBanner()
	{
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;
			for (const auto& line : global->config->specialBannerLines)
			{
				if (line.starts_with(L"<TRA"))
					Hk::Message::FMsg(client, line);
				else
					PrintUserCmdText(client, line);
			}
		}
	}

	/** @ingroup Chat
	 * @brief Show the next standard banner to all players.
	 */
	static void ShowStandardBanner()
	{
		if (global->config->standardBannerLines.empty())
			return;

		static size_t curStandardBanner = 0;
		if (++curStandardBanner >= global->config->standardBannerLines.size())
			curStandardBanner = 0;

		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;

			if (global->config->standardBannerLines[curStandardBanner].starts_with(L"<TRA"))
				Hk::Message::FMsg(client, global->config->standardBannerLines[curStandardBanner]);
			else
				PrintUserCmdText(client, global->config->standardBannerLines[curStandardBanner]);
		}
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
	 * @brief Returns the preset message in this slot. If there is none, tells the player why and returns an empty string.
	 */
	std::wstring GetPresetMessage(ClientId client, uint slot)
	{
		if (!global->config->enableSetMessage)
		{
			PrintUserCmdText(client, L"Set commands disabled");
			return L"";
		}

		if (slot >= NumberOfSlots)
		{
			PrintUserCmdText(client, L"ERR The slots are 0 to 9");
			return L"";
		}

		const auto iter = global->info.find(client);
		if (iter == global->info.end() || iter->second.slots[slot].empty())
		{
			PrintUserCmdText(client, L"ERR No message defined");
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
		if (static int specialBannerTimer = 0; ++specialBannerTimer > global->config->specialBannerTimeout)
		{
			specialBannerTimer = 0;
			ShowSpecialBanner();
		}

		if (static int standardBannerTimer = 0; ++standardBannerTimer > global->config->standardBannerTimeout)
		{
			standardBannerTimer = 0;
			ShowStandardBanner();
		}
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
			for (const auto& word : global->config->swearWords)
			{
				if (chatMsg.find(word) != -1)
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
						    global->config->swearingTempBanDuration,
						    std::format(L"Swearing tempban for {} minutes.", global->config->swearingTempBanDuration));

						if (global->config->disconnectSwearingInSpaceRange > 0.0f)
						{
							std::wstring msg = global->config->disconnectSwearingInSpaceMsg;
							msg = ReplaceStr(msg, L"%time", GetTimeString(FLHookConfig::i()->messages.dieMsg));
							msg = ReplaceStr(msg, L"%player", charname);
							PrintLocalUserCmdText(client, msg, global->config->disconnectSwearingInSpaceRange);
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
	bool SendChat(ClientId& client, const uint& msgTarget, const uint& msgSize, void** rdlReader)
	{
		// Return immediately if the chat line is the time.
		if (global->sendingTime)
			return false;

		// Ignore group messages (I don't know if they ever get here
		if (msgTarget == 0x10004)
			return false;

		if (global->config->suppressMistypedCommands)
		{
			const std::wstring chatMsg = Hk::Message::ReadChatText(*rdlReader, msgSize);

			// Find the ': ' which indicates the end of the sending player name.
			const size_t textStartPos = chatMsg.find(L": ");
			if (textStartPos != std::string::npos &&
			    ((chatMsg.find(L": /") == textStartPos && chatMsg.find(L": //") != textStartPos) || chatMsg.find(L": .") == textStartPos))
			{
				return true;
			}
		}

		if (global->info[client].showChatTime)
		{
			// Send time with gray color (BEBEBE) in small text (90) above the chat
			// line.
			global->sendingTime = true;
			Hk::Message::FMsg(
			    client, L"<TRA data=\"0xBEBEBE90\" mask=\"-1\"/><TEXT>" + XMLText(GetTimeString(FLHookConfig::i()->messages.dieMsg)) + L"</TEXT>");
			global->sendingTime = false;
		}
		return false;
	}

	/** @ingroup Chat
	 * @brief Set a preset message
	 */
	void UserCmd_SetMsg(ClientId client, uint slot, const Text& msg)
	{
		if (!global->config->enableSetMessage)
		{
			PrintUserCmdText(client, L"Set commands disabled");
			return;
		}

		if (slot >= NumberOfSlots)
		{
			PrintUserCmdText(client, L"ERR The slots are 0 to 9");
			return;
		}

		Hk::Ini::SetCharacterIni(client, L"msg." + std::to_wstring(slot), msg);

		// Update the character cache
		global->info[client].slots[slot] = msg;
		PrintUserCmdText(client, L"OK");
	}

	/** @ingroup Chat
	 * @brief Show preset messages
	 */
	void UserCmd_ShowMsgs(ClientId client)
	{
		if (!global->config->enableSetMessage)
		{
			PrintUserCmdText(client, L"Set commands disabled");
			return;
		}
		const auto iter = global->info.find(client);
		if (iter == global->info.end())
		{
			PrintUserCmdText(client, L"ERR No messages");
			return;
		}

		for (int i = 0; i < NumberOfSlots; i++)
		{
			PrintUserCmdText(client, std::format(L"{}: {}", i, iter->second.slots[i]));
		}
		PrintUserCmdText(client, L"OK");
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
	 * @brief Commands for the preset messages, e.g. /5, /s5 and /l5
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
		if (global->config->enableMe)
		{
			const std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));
			SystemId systemId = Hk::Player::GetSystem(client).value();

			// Encode message using the death message style (red text).
			std::wstring XMLMsg = L"<TRA data=\"" + FLHookConfig::i()->messages.msgStyle.deathMsgStyle + L"\" mask=\"-1\"/> <TEXT>";
			XMLMsg += charname + L" ";
			XMLMsg += XMLText(text);
			XMLMsg += L"</TEXT>";

			RedText(XMLMsg, systemId);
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
		if (global->config->enableDo)
		{
			SystemId systemId = Hk::Player::GetSystem(client).value();

			// Encode message using the death message style (red text).
			std::wstring XMLMsg = L"<TRA data=\"" + FLHookConfig::i()->messages.msgStyle.deathMsgStyle + L"\" mask=\"-1\"/> <TEXT>";
			XMLMsg += XMLText(text);
			XMLMsg += L"</TEXT>";

			RedText(XMLMsg, systemId);
		}
		else
		{
			PrintUserCmdText(client, L"Command not enabled.");
		}
	}

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/setmsg", L"<slot> <message>", UserCmd_SetMsg, L"Sets a preset message. The slots are 0 to 9."),
	    PlayerCommand(L"/showmsgs", L"", UserCmd_ShowMsgs, L"Show your preset messages."),
	    PlayerCommand(L"/<slot>", L"", UserCmd_Msg, L"Send the preset message from this slot, e.g. /5."),
	    PlayerCommand(L"/s<slot>", L"", UserCmd_SMsg, L"Send the preset message from this slot to system chat, e.g. /s5."),
	    PlayerCommand(L"/l<slot>", L"", UserCmd_LMsg, L"Send the preset message from this slot to local chat, e.g. /l5."),
	    PlayerCommand(L"/r<slot>", L"", UserCmd_RMsg, L"Reply to the last person to PM you with the preset message from this slot, e.g. /r5."),
	    PlayerCommand(L"/g<slot>", L"", UserCmd_GMsg, L"Send the preset message from this slot to group chat, e.g. /g5."),
	    PlayerCommand(L"/t<slot>", L"", UserCmd_TMsg, L"Send the preset message from this slot to your target, e.g. /t5."),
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
REFL_AUTO(type(Config), field(greetingBannerLines, AttrHelp("What players see when they log in, one line each.")),
    field(specialBannerLines, AttrHelp("The special banner that is shown to everyone from time to time.")),
    field(standardBannerLines, AttrHelp("The standard banner that is shown to everyone from time to time.")),
    field(specialBannerTimeout, AttrHelp("How often the special banner is shown, in seconds.")),
    field(standardBannerTimeout, AttrHelp("How often the standard banner is shown, in seconds.")),
    field(suppressMistypedCommands, AttrHelp("Doesn't show mistyped commands to the other players.")),
    field(enableSetMessage, AttrHelp("Lets players use /setmsg and /showmsg to save messages.")), field(enableMe, AttrHelp("Lets players use /me.")),
    field(enableDo, AttrHelp("Lets players use /do.")),
    field(disconnectSwearingInSpaceMsg, AttrHelp("What players nearby are told when someone is kicked for swearing.")),
    field(disconnectSwearingInSpaceRange, AttrHelp("How far away this message is seen, in metres.")),
    field(swearWords, AttrHelp("Players who write one of these words are banned for a time.")),
    field(swearingTempBanDuration, AttrHelp("How long they are banned, in minutes.")));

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
