#include "Commands/Commands.hpp"

/**
 * @brief The command getclientid: shows the client ID of a player.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetClientID(CCmds* admin, const CharacterName& player)
{
	if (const auto client = Hk::Client::GetClientIdFromCharName(player); !admin->HasFailed(client))
		admin->Print(std::format("clientid={}\nOK\n", client.value()), std::format("{} has the ID {}.", ToNarrow(player), client.value()));
}

/**
 * @brief Describes where a player is.
 * @param player The player.
 * @return The place, for example "Planet Manhattan, New York".
 */
static std::wstring DescribePlace(const PlayerInfo& player)
{
	const auto systemName = Hk::Message::GetSystemName(player.system);
	const auto* base = Universe::get_base(CreateID(ToNarrow(player.base).c_str()));
	return base ? std::format(L"{}, {}", Hk::Message::GetWStringFromIdS(base->baseIdS), systemName) : systemName;
}

/**
 * @brief Prints one line about a player.
 * @param admin Who has typed the command.
 * @param player The player.
 */
static void PrintPlayer(CCmds* admin, const PlayerInfo& player)
{
	const auto ping = player.connectionInfo.dwRoundTripLatencyMS;
	admin->Print(ToNarrow(std::format(L"charname={} clientid={} ip={} host={} ping={} base={} system={}",
	                 player.character,
	                 player.client,
	                 player.ip,
	                 player.hostName,
	                 ping,
	                 player.base,
	                 player.system)),
	    ToNarrow(std::format(L"{} = {} ({}), {} ms, {}", player.client, player.character, DescribePlace(player), ping, player.ip)));
}

/**
 * @brief Prints one line about a player, the way that some programs expect it.
 * @param admin Who has typed the command.
 * @param player The player.
 */
static void PrintPlayerInOldForm(CCmds* admin, const PlayerInfo& player)
{
	admin->Print(ToNarrow(std::format(L"Name: {}, Id: {}, IP: {}, Host: {}, Ping: {}, Base: {}, System: {}\n",
	    player.character,
	    player.client,
	    player.ip,
	    player.hostName,
	    player.connectionInfo.dwRoundTripLatencyMS,
	    player.base,
	    player.system)));
}

/**
 * @brief The command players: prints one player, or all of them.
 * @param admin Who has typed the command.
 * @param name The player, or nothing for all of them.
 */
template<void (*print)(CCmds*, const PlayerInfo&)>
static void ShowPlayers(CCmds* admin, const std::optional<CharacterName>& name)
{
	if (name)
	{
		if (const auto player = Hk::Admin::GetPlayerInfo(*name, false); !admin->HasFailed(player))
			print(admin, player.value());
		return;
	}

	const auto players = Hk::Admin::GetPlayers();
	for (const auto& player : players)
		print(admin, player);
	if (players.empty() && !admin->IsProgram())
		admin->Print("Nobody is online.");
	admin->Ok();
}

/**
 * @brief The command getplayerids: lists the players with their client IDs.
 * @param admin Who has typed the command.
 */
static void GetPlayerIds(CCmds* admin)
{
	for (const auto& player : Hk::Admin::GetPlayers())
		admin->Print(std::format("{} = {} | ", ToNarrow(player.character), player.client));

	admin->Ok();
}

/**
 * @brief The command getgroupmembers: lists the group that a player is in.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void GetGroupMembers(CCmds* admin, const CharacterName& player)
{
	const auto members = Hk::Player::GetGroupMembers(player);
	if (admin->HasFailed(members))
		return;

	admin->Print(std::format("groupsize={}", members.value().size()), std::format("The group has {} members.", members.value().size()));
	for (const auto& member : members.value())
	{
		const auto name = ToNarrow(member.character);
		admin->Print(std::format("id={} charname={}", member.client, name), std::format("{} = {}", member.client, name));
	}
	admin->Ok();
}

/**
 * @brief The command isonserver: shows whether a player is online.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 */
static void IsOnServer(CCmds* admin, const CharacterName& player)
{
	const auto account = Hk::Client::GetAccountByCharName(player);
	if (admin->HasFailed(account))
		return;

	if (Hk::Client::GetClientIdFromAccount(account.value()).has_error())
		admin->Print("onserver=no\nOK\n", std::format("{} is not online.", ToNarrow(player)));
	else
		admin->Print("onserver=yes\nOK\n", std::format("{} is online.", ToNarrow(player)));
}

/**
 * @brief The command moneyfixlist: lists the players whose credits still have to be corrected.
 * @param admin Who has typed the command.
 */
static void MoneyFixList(CCmds* admin)
{
	bool isEmpty = true;
	for (ClientId client : Hk::Client::GetClients())
	{
		if (ClientInfo[client].moneyFixes.empty())
			continue;
		admin->Print(std::format("id={}", client), std::format("{} = {}", client, ToNarrow(Hk::Client::GetCharacterNameByID(client).value_or(L""))));
		isEmpty = false;
	}

	if (isEmpty)
		admin->Print("OK", "The credits of all players are right.");
	else
		admin->Ok();
}

/** @brief The commands about players. */
std::vector<Command> AdminCommands::Players()
{
	return {
	    AdminCommand(RIGHT_OTHER, L"getclientid", L"<player>", GetClientID, L"Shows the client ID of a player."),
	    AdminCommand(RIGHT_OTHER,
	        {L"players", L"getplayers", L"getplayerinfo"},
	        L"[player]",
	        ShowPlayers<PrintPlayer>,
	        L"Lists the players with their IDs, where they are, and their connections, or only one player."),
	    OnlyForPrograms(AdminCommand(RIGHT_OTHER, {L"xgetplayers", L"xgetplayerinfo"}, L"[player]", ShowPlayers<PrintPlayerInOldForm>, L"")),
	    OnlyForPrograms(AdminCommand(RIGHT_OTHER, L"getplayerids", L"", GetPlayerIds, L"")),
	    AdminCommand(RIGHT_OTHER, L"getgroupmembers", L"<player>", GetGroupMembers, L"Lists the group that a player is in."),
	    AdminCommand(RIGHT_OTHER, L"isonserver", L"<player>", IsOnServer, L"Shows whether a player is online."),
	    AdminCommand(RIGHT_OTHER, L"moneyfixlist", L"", MoneyFixList, L"Lists the players whose credits still have to be corrected."),
	};
}
