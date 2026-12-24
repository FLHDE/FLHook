#include "Chat.h"

namespace Plugins::Chat
{
	void ForgetPlayer(ClientId client)
	{
		for (auto& [_, info] : global->info)
		{
			if (info.lastPmClientId == client)
				info.lastPmClientId = UINT_MAX;
			if (info.targetClientId == client)
				info.targetClientId = UINT_MAX;
		}
	}

	void SetTarget(const ClientId& client, struct XSetTarget const& target)
	{
		const auto targetClient = Hk::Client::GetClientIdByShip(target.iSpaceId);
		if (const auto info = global->info.find(client); targetClient.has_value() && info != global->info.end())
			info->second.targetClientId = targetClient.value();
	}

	void UserCmd_ReplyToLastPMSender(ClientId client, const std::optional<Text>& msg)
	{
		const uint sender = global->info[client].lastPmClientId;
		if (sender == UINT_MAX)
		{
			PrintUserCmdText(client, L"Nobody who is online has sent you a private message.");
			return;
		}

		if (!msg)
		{
			PrintUserCmdText(client, std::format(L"The last private message is from {}.", ToWChar(Players.GetActiveCharacterName(sender))));
			return;
		}

		global->info[sender].lastPmClientId = client;
		Hk::Message::SendPrivateChat(client, sender, *msg);
	}

	void UserCmd_SendToLastTarget(ClientId client, const Text& msg)
	{
		const uint target = global->info[client].targetClientId;
		if (target == UINT_MAX)
		{
			PrintUserCmdText(client, L"You have not targeted a player.");
			return;
		}

		global->info[target].lastPmClientId = client;
		Hk::Message::SendPrivateChat(client, target, msg);
	}

	void UserCmd_PrivateMsg(ClientId client, const CharacterName& targetCharname, const Text& msg)
	{
		const std::wstring charname = ToWChar(Players.GetActiveCharacterName(client));

		if (!Hk::Client::GetAccountByCharName(targetCharname))
		{
			PrintUserCmdText(client, std::format(L"There is no player {}.", targetCharname));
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
			PrintUserCmdText(client, std::format(L"{} is not online, and gets the message as mail.", targetCharname));
		}
		else
		{
			global->info[clientId.value()].lastPmClientId = client;
			Hk::Message::SendPrivateChat(client, clientId.value(), msg);
		}
	}

	void UserCmd_FactionMsg(ClientId client, const std::wstring& charnamePrefix, const Text& msg)
	{
		if (charnamePrefix.size() < 3)
		{
			PrintUserCmdText(client, L"The tag has to have at least 3 characters.");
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
			PrintUserCmdText(client, L"Nobody who is online has this in their name.");
	}
} // namespace Plugins::Chat
