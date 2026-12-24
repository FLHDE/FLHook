#include "Chat.h"

namespace Plugins::Chat
{
	/** @ingroup Chat
	 * @brief Load the msgs for specified client Id into memory.
	 */
	void LoadMsgs(ClientId client)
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
	 * @brief Replace #t and #c tags with current target name and current ship location. Return false if tags cannot be replaced.
	 */
	static bool ReplaceMessageTags(ClientId client, const ClientInfo& clientData, std::wstring& msg)
	{
		if (msg.find(L"#t") != -1)
		{
			if (clientData.targetClientId == UINT_MAX)
			{
				PrintUserCmdText(client, L"You have not targeted a player.");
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
				PrintUserCmdText(client, L"You have to be in space.");
				return false;
			}

			msg = ReplaceStr(msg, L"#c", Hk::Math::VectorToSectorCoord(system.value(), location.value().first));
		}

		return true;
	}

	/** @ingroup Chat
	 * @brief Returns the saved message in this slot. If there is none, tells the player why and returns an empty string.
	 */
	static std::wstring GetPresetMessage(ClientId client, uint slot)
	{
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
	 * @brief Lists the saved messages
	 */
	static void ShowSavedMessages(ClientId client)
	{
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
	 * @brief Saves a message, or lists the saved ones.
	 */
	void UserCmd_SetMsg(ClientId client, std::optional<uint> slot, const std::optional<Text>& msg)
	{
		if (!slot)
		{
			ShowSavedMessages(client);
			return;
		}

		if (*slot >= NumberOfSlots || !msg)
		{
			PrintUserCmdText(client, L"Type a number from 0 to 9 and then the message, for example /setmsg 5 Hello.");
			return;
		}

		Hk::Ini::SetCharacterIni(client, L"msg." + std::to_wstring(*slot), *msg);

		// Update the character cache
		global->info[client].slots[*slot] = *msg;
		PrintUserCmdText(client, std::format(L"Saved. Type /{} to send it.", *slot));
		PrintUserCmdText(
		    client, std::format(L"/s{0} sends it to the system, /l{0} to players nearby, /g{0} to your group, /t{0} to your target, /r{0} as a reply.", *slot));
	}

	/** @ingroup Chat
	 * @brief Commands that send a saved message, e.g. /5, /s5 and /l5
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
} // namespace Plugins::Chat
