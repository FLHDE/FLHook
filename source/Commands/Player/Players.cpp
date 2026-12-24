#include "Commands/Commands.hpp"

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

static void UserCmd_ID(ClientId client)
{
	PrintUserCmdText(client, std::format(L"Your ID is {}.", client));
}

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
		Hk::Player::AddCash(client, cash);
		PrintUserCmdText(client, std::format(L"{} You still have your credits.", Hk::Err::ErrGetText(addition.error())));
		return;
	}

	const auto amount = ToMoneyStr(cash.value);
	PrintUserCmdText(client, std::format(L"You have given {} credits to {}.", amount, target.name));
	PrintUserCmdText(target.client, std::format(L"{} has given you {} credits.", Hk::Client::GetCharacterNameByID(client).value(), amount));

	Hk::Player::SaveChar(client);
	Hk::Player::SaveChar(target.client);
}

std::vector<Command> PlayerCommands::Players()
{
	return {
	    PlayerCommand(L"/list",
	        L"[name]",
	        UserCmd_List,
	        L"Lists the players who are online, with their ID, faction and ship. With a part of a name, only those with that name."),
	    PlayerCommand(L"/id", L"", UserCmd_ID, L"Shows your ID. Others can type it instead of your name."),
	    PlayerCommand(
	        {L"/invite", L"/i"}, L"[player]", UserCmd_Invite, L"Invites a player to your group. Without a name, it is the one that you have targeted."),
	    PlayerCommand({L"/factioninvite", L"/fi"}, L"<tag>", UserCmd_FactionInvite, L"Invites everyone who has this in their name to your group."),
	    CannotBeUndone(PlayerCommand(L"/givecash", L"<player> <amount>", UserCmdGiveCash, L"Gives credits to a player who is online.")),
	};
}
