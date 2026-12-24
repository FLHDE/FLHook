#include "Commands/Commands.hpp"

static void GetClientID(CCmds* admin, const CharacterName& player)
{
	if (const auto client = Hk::Client::GetClientIdFromCharName(player); !admin->HasFailed(client))
		admin->Print(std::format("clientid={}\nOK\n", client.value()), std::format("{} has the ID {}.", wstos(player), client.value()));
}

//! Describes where a player is, for example "Planet Manhattan, New York".
static std::wstring DescribePlace(const PlayerInfo& player)
{
	const auto* system = Universe::get_system(player.iSystem);
	const auto systemName = system ? Hk::Message::GetWStringFromIdS(system->strid_name) : player.wscSystem;
	const auto* base = Universe::get_base(CreateID(wstos(player.wscBase).c_str()));
	return base ? std::format(L"{}, {}", Hk::Message::GetWStringFromIdS(base->baseIdS), systemName) : systemName;
}

static void PrintPlayer(CCmds* admin, const PlayerInfo& player)
{
	const auto ping = player.connectionInfo.dwRoundTripLatencyMS;
	admin->Print(wstos(std::format(L"charname={} clientid={} ip={} host={} ping={} base={} system={}",
	                 player.character,
	                 player.client,
	                 player.wscIP,
	                 player.wscHostname,
	                 ping,
	                 player.wscBase,
	                 player.wscSystem)),
	    wstos(std::format(L"{} = {} ({}), {} ms, {}", player.client, player.character, DescribePlace(player), ping, player.wscIP)));
}

static void PrintPlayerInOldForm(CCmds* admin, const PlayerInfo& player)
{
	admin->Print(wstos(std::format(L"Name: {}, Id: {}, IP: {}, Host: {}, Ping: {}, Base: {}, System: {}\n",
	    player.character,
	    player.client,
	    player.wscIP,
	    player.wscHostname,
	    player.connectionInfo.dwRoundTripLatencyMS,
	    player.wscBase,
	    player.wscSystem)));
}

//! Prints one player, or all of them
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

static void GetPlayerIds(CCmds* admin)
{
	for (const auto& player : Hk::Admin::GetPlayers())
		admin->Print(std::format("{} = {} | ", wstos(player.character), player.client));

	admin->Ok();
}

static void GetGroupMembers(CCmds* admin, const CharacterName& player)
{
	const auto members = Hk::Player::GetGroupMembers(player);
	if (admin->HasFailed(members))
		return;

	admin->Print(std::format("groupsize={}", members.value().size()), std::format("The group has {} members.", members.value().size()));
	for (const auto& member : members.value())
	{
		const auto name = wstos(member.character);
		admin->Print(std::format("id={} charname={}", member.client, name), std::format("{} = {}", member.client, name));
	}
	admin->Ok();
}

static void IsOnServer(CCmds* admin, const CharacterName& player)
{
	const auto account = Hk::Client::GetAccountByCharName(player);
	if (admin->HasFailed(account))
		return;

	if (Hk::Client::GetClientIdFromAccount(account.value()).has_error())
		admin->Print("onserver=no\nOK\n", std::format("{} is not online.", wstos(player)));
	else
		admin->Print("onserver=yes\nOK\n", std::format("{} is online.", wstos(player)));
}

static void MoneyFixList(CCmds* admin)
{
	PlayerData* playerDb = nullptr;
	while ((playerDb = Players.traverse_active(playerDb)))
	{
		ClientId client = playerDb->iOnlineId;

		if (!ClientInfo[client].lstMoneyFix.empty())
			admin->Print(std::format("id={}", client));
	}

	admin->Ok();
}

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
