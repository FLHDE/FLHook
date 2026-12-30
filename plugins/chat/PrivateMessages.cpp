#include "Chat.hpp"

namespace Plugins::Chat
{
	/** @brief Makes sure that /reply and /target don't reach a player who has left, or whoever gets the same client ID after that. */
	void ForgetPlayer(ClientId client)
	{
		for (auto& [_, info] : global->info)
		{
			if (info.lastSenderId == client)
				info.lastSenderId = UINT_MAX;
			if (info.targetClientId == client)
				info.targetClientId = UINT_MAX;
		}
	}

	/**
	 * @brief Checks whether somebody can get a private message.
	 * @param client The player, or UINT_MAX for nobody.
	 * @return False if there is no player, or if they are in the character menu.
	 */
	static bool IsReachable(uint client)
	{
		return client != UINT_MAX && !Hk::Client::IsInCharSelectMenu(client);
	}

	/** @brief Remembers which player was targeted last. */
	void SetTarget(const ClientId& client, struct XSetTarget const& target)
	{
		const auto targetClient = Hk::Client::GetClientIdByShip(target.iSpaceId);
		if (const auto info = global->info.find(client); targetClient.has_value() && info != global->info.end())
			info->second.targetClientId = targetClient.value();
	}

	/** @brief The command /reply: without a message it tells who has sent the last private message. */
	void UserCmdReplyToLastPMSender(ClientId client, const std::optional<Text>& message)
	{
		const uint sender = global->info[client].lastSenderId;
		if (!IsReachable(sender))
		{
			PrintUserCmdText(client, L"Nobody who is online has sent you a private message.");
			return;
		}

		if (!message)
		{
			PrintUserCmdText(client, std::format(L"The last private message is from {}.", ToWChar(Players.GetActiveCharacterName(sender))));
			return;
		}

		global->info[sender].lastSenderId = client;
		Hk::Message::SendPrivateChat(client, sender, *message);
	}

	/** @brief The command /target: sends a private message to the player who is targeted. */
	void UserCmdSendToLastTarget(ClientId client, const Text& message)
	{
		const uint target = global->info[client].targetClientId;
		if (!IsReachable(target))
		{
			PrintUserCmdText(client, L"You have not targeted a player.");
			return;
		}

		global->info[target].lastSenderId = client;
		Hk::Message::SendPrivateChat(client, target, message);
	}

	/** @brief The command /privatemsg: if the player is offline, they get the message as mail. */
	void UserCmdPrivateMsg(ClientId client, const CharacterName& targetCharacterName, const Text& message)
	{
		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

		if (!Hk::Client::GetAccountByCharName(targetCharacterName))
		{
			PrintUserCmdText(client, std::format(L"There is no player {}.", targetCharacterName));
			return;
		}

		const auto clientId = Hk::Client::GetClientIdFromCharName(targetCharacterName);
		if (clientId.has_error())
		{
			MailManager::MailItem item;
			item.author = ToNarrow(characterName);
			item.subject = "Private Message";
			item.body = ToNarrow(message);
			MailManager::Get()->SendNewMail(targetCharacterName, item);
			MailManager::Get()->SendMailNotification(targetCharacterName);
			PrintUserCmdText(client, std::format(L"{} is not online, and gets the message as mail.", targetCharacterName));
		}
		else
		{
			global->info[clientId.value()].lastSenderId = client;
			Hk::Message::SendPrivateChat(client, clientId.value(), message);
		}
	}

	/** @brief The command /factionmsg: sends a message to all players with a tag in their name. */
	void UserCmdFactionMsg(ClientId client, const std::wstring& namePrefix, const Text& message)
	{
		if (namePrefix.size() < 3)
		{
			PrintUserCmdText(client, L"The tag has to have at least 3 characters.");
			return;
		}

		std::wstring sender = ToWChar(Players.GetActiveCharacterName(client));
		bool hasSenderReceived = false;
		bool isSent = false;
		for (const auto& player : Hk::Admin::GetPlayers())
		{
			if (ToLower(player.character).find(ToLower(namePrefix)) == std::string::npos)
				continue;

			if (player.client == client)
				hasSenderReceived = true;

			Hk::Message::FormatSendChat(player.client, sender, message, L"FF7BFF");
			isSent = true;
		}
		if (!hasSenderReceived)
			Hk::Message::FormatSendChat(client, sender, message, L"FF7BFF");

		if (!isSent)
			PrintUserCmdText(client, L"Nobody who is online has this in their name.");
	}
} // namespace Plugins::Chat
