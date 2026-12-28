#include "Commands/Commands.hpp"

/**
 * @brief Finds the faction that a player belongs to.
 * @param client The player.
 * @return What players call it, or an empty text if there is none.
 */
static std::wstring GetFactionName(ClientId client)
{
	const auto nickname = Hk::Player::GetAffiliation(client);
	return nickname.has_error() ? L"" : Hk::Message::GetFactionName(nickname.value());
}

/**
 * @brief The command /list: lists the players who are online, with their ID, faction and ship.
 * @param client The player.
 * @param name A part of a name, to list only those with that name.
 */
static void UserCmdList(ClientId client, const std::optional<Text>& name)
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
static void UserCmdID(ClientId client)
{
	PrintUserCmdText(client, std::format(L"Your ID is {}.", client));
}

/**
 * @brief Invites a player to a group, the same as when the game sends /i.
 * @param client The player who invites.
 * @param characterName The name of the other player.
 */
static void InvitePlayer(ClientId client, const std::wstring& characterName)
{
	std::wstring xml = L"<TEXT>/i " + XMLText(characterName) + L"</TEXT>";
	char buffer[0xFFFF];
	uint usedSize = 0;
	if (Hk::Message::FMsgEncodeXML(xml, buffer, sizeof buffer, usedSize).has_error())
	{
		PrintUserCmdText(client, L"This did not work.");
		return;
	}

	CHAT_ID id {};
	id.iId = client;
	CHAT_ID toId {};
	toId.iId = 0x00010001;
	Server.SubmitChat(id, usedSize, buffer, toId, -1);
	PrintUserCmdText(client, std::format(L"You have invited {} to your group.", characterName));
}

/**
 * @brief The command /invite: invites a player to a group.
 * @param client The player who invites.
 * @param player The other player. Without one, it is the one who is targeted.
 */
static void UserCmdInvite(ClientId client, const std::optional<OnlinePlayer>& player)
{
	if (player)
	{
		InvitePlayer(client, player->name);
		return;
	}

	const auto target = Hk::Player::GetTargetClientID(client);
	if (target.has_error())
	{
		PrintUserCmdText(client, L"Target the player that you want to invite, or type /invite <player>.");
		return;
	}

	if (const auto name = Hk::Client::GetCharacterNameByID(target.value()); !HasFailed(client, name))
		InvitePlayer(client, name.value());
}

/**
 * @brief The command /factioninvite: invites everyone who has the same tag in their name to a group.
 * @param client The player who invites.
 * @param tag The part of the name.
 */
static void UserCmdFactionInvite(ClientId client, const std::wstring& tag)
{
	if (tag.size() < 3)
	{
		PrintUserCmdText(client, L"The tag has to have at least 3 characters.");
		return;
	}

	const auto namePrefix = ToLower(tag);
	bool isSent = false;

	for (const auto& player : Hk::Admin::GetPlayers())
	{
		if (ToLower(player.character).find(namePrefix) == std::string::npos)
			continue;

		if (player.client == client)
			continue;

		InvitePlayer(client, player.character);
		isSent = true;
	}

	if (!isSent)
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
	PrintUserCmdText(target.client, std::format(L"{} has given you {} credits.", Hk::Client::GetCharacterNameByID(client).value_or(L""), amount));
}

/**
 * @brief The command /universe: sends a chat message to everyone on the server.
 * @param client The player.
 * @param message The message.
 */
static void UserCmdUniverse(ClientId client, const Text& message)
{
	Hk::Message::SendUniverseChat(client, message);
}

/** @brief The commands about players. */
std::vector<Command> PlayerCommands::Players()
{
	return {
	    PlayerCommand(L"/list",
	        L"[name]",
	        UserCmdList,
	        L"Lists the players who are online, with their ID, faction and ship. With a part of a name, only those with that name."),
	    PlayerCommand(L"/id", L"", UserCmdID, L"Shows your ID. Others can type it instead of your name."),
	    PlayerCommand({L"/universe", L"/u"}, L"<message>", UserCmdUniverse, L"Sends a message to everyone on the server."),
	    PlayerCommand(
	        {L"/invite", L"/i"}, L"[player]", UserCmdInvite, L"Invites a player to your group. Without a name, it is the one that you have targeted."),
	    PlayerCommand({L"/factioninvite", L"/fi"}, L"<tag>", UserCmdFactionInvite, L"Invites everyone who has this in their name to your group."),
	    CannotBeUndone(PlayerCommand(L"/givecash", L"<player> <amount>", UserCmdGiveCash, L"Gives credits to a player who is online.")),
	};
}
