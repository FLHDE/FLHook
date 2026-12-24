#include "Commands/Commands.hpp"

/**
 * @brief Finds the faction that a player belongs to.
 * @param client The player.
 * @return What players call it, or an empty text if there is none.
 */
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

/**
 * @brief The command /list: lists the players who are online, with their ID, faction and ship.
 * @param client The player.
 * @param name A part of a name, to list only those with that name.
 */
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

/**
 * @brief The command /id: shows the client ID of the player.
 * @param client The player.
 */
static void UserCmd_ID(ClientId client)
{
	PrintUserCmdText(client, std::format(L"Your ID is {}.", client));
}

/**
 * @brief Invites a player to a group, the same as when the game sends /i.
 * @param client The player who invites.
 * @param characterName The name of the other player.
 */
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

/**
 * @brief The command /invite: invites a player to a group.
 * @param client The player who invites.
 * @param player The other player. Without one, it is the one who is targeted.
 */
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

/**
 * @brief The command /factioninvite: invites everyone who has the same tag in their name to a group.
 * @param client The player who invites.
 * @param tag The part of the name.
 */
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

/**
 * @brief The command /givecash: gives credits to another player.
 * @param client The player who gives them.
 * @param target The player who gets them.
 * @param cash The number of credits.
 */
static void UserCmdGiveCash(ClientId client, const OnlinePlayer& target, Credits cash)
{
	if (client == target.client)
	{
		PrintUserCmdText(client, L"You can't give credits to yourself.");
		return;
	}

	if (cash == 0)
	{
		PrintUserCmdText(client, L"The amount has to be more than 0.");
		return;
	}

	if (!Hk::Player::CanPay(client, cash))
		return;

	if (const auto gift = Hk::Player::GiveCash(client, target.client, cash); gift.has_error())
	{
		PrintUserCmdText(client, std::format(L"{} You still have your credits.", Hk::Err::ErrGetText(gift.error())));
		return;
	}

	const auto amount = ToMoneyStr(cash.value);
	PrintUserCmdText(client, std::format(L"You have given {} credits to {}.", amount, target.name));
	PrintUserCmdText(target.client, std::format(L"{} has given you {} credits.", Hk::Client::GetCharacterNameByID(client).value(), amount));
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
