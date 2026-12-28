#include "Chat.hpp"

namespace Plugins::Chat
{
	/** @brief Reads the saved messages of a player from the character file. */
	void LoadMsgs(ClientId client)
	{
		for (int slot = 0; slot < NUMBER_OF_SLOTS; slot++)
		{
			global->info[client].slots[slot] = Hk::Ini::GetCharacterIniString(client, std::format(L"msg.{}", slot));
		}

		global->info[client].showChatTime = Hk::Ini::GetCharacterIniBool(client, L"msg.chat_time");
	}

	/**
	 * @brief Replaces #t with the name of the target, and #c with the position of the ship.
	 * @param client The player.
	 * @param clientData What is known about the player.
	 * @param message The message.
	 * @return False if one of them is not known.
	 */
	static bool ReplaceMessageTags(ClientId client, const ClientInfo& clientData, std::wstring& message)
	{
		if (message.find(L"#t") != -1)
		{
			const auto targetName = Hk::Client::GetCharacterNameByID(clientData.targetClientId);
			if (targetName.has_error())
			{
				PrintUserCmdText(client, L"You have not targeted a player.");
				return false;
			}

			message = ReplaceStr(message, L"#t", targetName.value());
		}

		if (message.find(L"#c") != -1)
		{
			const auto location = Hk::Solar::GetLocation(client, IdType::Client);
			const auto system = Hk::Player::GetSystem(client);
			if (location.has_error() || system.has_error())
			{
				PrintUserCmdText(client, L"You have to be in space.");
				return false;
			}

			message = ReplaceStr(message, L"#c", Hk::Math::VectorToSectorCoord(system.value(), location.value().first));
		}

		return true;
	}

	/**
	 * @brief Finds a saved message. If there is none, tells the player why.
	 * @param client The player.
	 * @param slot The number of the message.
	 * @return The message, or an empty text.
	 */
	static std::wstring GetPresetMessage(ClientId client, uint slot)
	{
		if (slot >= NUMBER_OF_SLOTS)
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

		std::wstring message = iter->second.slots[slot];
		if (!ReplaceMessageTags(client, iter->second, message))
			return L"";

		return message;
	}

	/**
	 * @brief The command /setmsg without arguments: lists the saved messages.
	 * @param client The player.
	 */
	static void ShowSavedMessages(ClientId client)
	{
		bool hasMessages = false;
		if (const auto info = global->info.find(client); info != global->info.end())
		{
			for (int slot = 0; slot < NUMBER_OF_SLOTS; slot++)
			{
				const auto& message = info->second.slots[slot];
				if (message.empty())
					continue;

				PrintUserCmdText(client, std::format(L"/{} {}", slot, message));
				hasMessages = true;
			}
		}
		if (!hasMessages)
			PrintUserCmdText(client, L"You have no saved messages. Type for example /setmsg 5 Hello, and then /5 to send it.");
	}

	/** @brief The command /setmsg: saves a message, or lists the saved ones. */
	void UserCmdSetMsg(ClientId client, std::optional<uint> slot, const std::optional<Text>& message)
	{
		if (!slot)
		{
			ShowSavedMessages(client);
			return;
		}

		if (*slot >= NUMBER_OF_SLOTS || !message)
		{
			PrintUserCmdText(client, L"Type a number from 0 to 9 and then the message, for example /setmsg 5 Hello.");
			return;
		}

		Hk::Ini::SetCharacterIni(client, std::format(L"msg.{}", *slot), *message);

		global->info[client].slots[*slot] = *message;
		PrintUserCmdText(client, std::format(L"Saved. Type /{} to send it.", *slot));
		PrintUserCmdText(client,
		    std::format(
		        L"/s{0} sends it to the system, /l{0} to players nearby, /u{0} to everyone, /g{0} to your group, /t{0} to your target, /r{0} as a reply.",
		        *slot));
	}

	/** @brief The command /s<0-9>: sends a saved message to the system. */
	void UserCmdSMsg(ClientId client, uint slot)
	{
		if (const auto message = GetPresetMessage(client, slot); !message.empty())
			Hk::Message::SendSystemChat(client, message);
	}

	/** @brief The command /l<0-9>: sends a saved message to the players nearby. */
	void UserCmdLMsg(ClientId client, uint slot)
	{
		if (const auto message = GetPresetMessage(client, slot); !message.empty())
			Hk::Message::SendLocalSystemChat(client, message);
	}

	/** @brief The command /u<0-9>: sends a saved message to everyone on the server. */
	void UserCmdUMsg(ClientId client, uint slot)
	{
		if (const auto message = GetPresetMessage(client, slot); !message.empty())
			Hk::Message::SendUniverseChat(client, message);
	}

	/** @brief The command /<0-9>: sends a saved message to those who also read it when the player types something. */
	void UserCmdMsg(ClientId client, uint slot)
	{
		switch (Hk::Message::GetNormalRecipient(client))
		{
			case SpecialChatIds::LOCAL:
				UserCmdLMsg(client, slot);
				break;
			case SpecialChatIds::UNIVERSE:
				UserCmdUMsg(client, slot);
				break;
			default:
				UserCmdSMsg(client, slot);
		}
	}

	/** @brief The command /r<0-9>: sends a saved message to whoever has sent the last private message. */
	void UserCmdRMsg(ClientId client, uint slot)
	{
		if (const auto message = GetPresetMessage(client, slot); !message.empty())
			UserCmdReplyToLastPMSender(client, Text {message});
	}

	/** @brief The command /g<0-9>: sends a saved message to the group. */
	void UserCmdGMsg(ClientId client, uint slot)
	{
		if (const auto message = GetPresetMessage(client, slot); !message.empty())
			Hk::Message::SendGroupChat(client, message);
	}

	/** @brief The command /t<0-9>: sends a saved message to the last target. */
	void UserCmdTMsg(ClientId client, uint slot)
	{
		if (const auto message = GetPresetMessage(client, slot); !message.empty())
			UserCmdSendToLastTarget(client, Text {message});
	}
} // namespace Plugins::Chat
