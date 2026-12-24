#include "Global.hpp"
#include "Features/Commands.hpp"
#include "Features/ShutdownTimer.hpp"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Answers
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

//! Tells the admin if something did not work, and returns whether that is the case.
template<typename T>
static bool HasFailed(CCmds* admin, const cpp::result<T, Error>& result)
{
	if (!result.has_error())
		return false;

	admin->PrintError(result.error());
	return true;
}

//! For the commands that have nothing to tell except whether they worked.
static void Answer(CCmds* admin, const cpp::result<void, Error>& result)
{
	if (!HasFailed(admin, result))
		admin->Ok();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Cash
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void GetCash(CCmds* admin, const CharacterName& player)
{
	if (const auto cash = Hk::Player::GetCash(player); !HasFailed(admin, cash))
		admin->Print(std::format("cash={}\nOK\n", cash.value()), std::format("{} has {} credits.", wstos(player), wstos(ToMoneyStr(cash.value()))));
}

static void SetCash(CCmds* admin, const CharacterName& player, Credits amount)
{
	const auto cash = Hk::Player::GetCash(player);
	if (HasFailed(admin, cash))
		return;

	Hk::Player::AdjustCash(player, amount - cash.value());
	GetCash(admin, player);
}

static void AddCash(CCmds* admin, const CharacterName& player, Credits amount)
{
	if (!HasFailed(admin, Hk::Player::AddCash(player, amount)))
		GetCash(admin, player);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Kick and ban
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Kick(CCmds* admin, const CharacterName& player, const std::optional<Text>& reason)
{
	Answer(admin, Hk::Player::KickReason(player, reason.value_or(Text {})));
}

static void Ban(CCmds* admin, const CharacterName& player)
{
	if (HasFailed(admin, Hk::Player::Ban(player, true)))
		return;

	admin->Print("Player banned", std::format("{} is banned.", wstos(player)));
	Answer(admin, Hk::Player::KickReason(player, L"Player banned"));
}

static void TempBan(CCmds* admin, const CharacterName& player, uint minutes)
{
	if (!FLHookConfig::i()->general.tempBansEnabled)
	{
		admin->Print("TempBan disabled", "Bans for some minutes are switched off in the settings.");
		return;
	}

	if (HasFailed(admin, Hk::Player::TempBan(player, minutes)))
		return;

	admin->Print("Player tempbanned", std::format("{} is banned for {} minutes.", wstos(player), minutes));
	Answer(admin, Hk::Player::KickReason(player, L"Player tempbanned"));
}

static void Unban(CCmds* admin, const CharacterName& player)
{
	Answer(admin, Hk::Player::Ban(player, false));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Beam and kill
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

/** Beam a player to a base. Works across systems but needs improvement of the path selection algorithm */
static void Beam(CCmds* admin, const CharacterName& player, const BaseName& baseName)
{
	try
	{
		const auto base = Hk::Solar::GetBaseByWildcard(baseName);
		if (HasFailed(admin, base) || HasFailed(admin, Hk::Player::Beam(player, base.value()->baseId)))
			return;

		const auto moved = std::format("Moved to {}", wstos(Hk::Message::GetWStringFromIdS(base.value()->baseIdS)));
		admin->Print(moved + "\nOK", moved + ".");
	}
	catch (...)
	{ // exception, kick player
		Hk::Player::Kick(player);
		admin->Fail("This did not work, so the player was kicked.");
	}
}

static void Kill(CCmds* admin, const CharacterName& player)
{
	Answer(admin, Hk::Player::Kill(player));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Reputation
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ResetRep(CCmds* admin, const CharacterName& player)
{
	Answer(admin, Hk::Player::ResetRep(player));
}

static void SetRep(CCmds* admin, const CharacterName& player, const Nickname<GameList::Factions>& repGroup, float value)
{
	Answer(admin, Hk::Player::SetRep(player, repGroup, value));
}

static void GetRep(CCmds* admin, const CharacterName& player, const Nickname<GameList::Factions>& repGroup)
{
	const auto rep = Hk::Player::GetRep(player, repGroup);
	if (HasFailed(admin, rep))
		return;

	admin->Print(std::format("feelings={}", rep.value()), std::format("{} likes {}: {}", wstos(repGroup), wstos(player), rep.value()));
	admin->Ok();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Messages
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Msg(CCmds* admin, const CharacterName& player, const Text& text)
{
	Answer(admin, Hk::Message::Msg(player, text));
}

static void MsgS(CCmds* admin, const Nickname<GameList::Systems>& system, const Text& text)
{
	Answer(admin, Hk::Message::MsgS(system, text));
}

static void MsgU(CCmds* admin, const Text& text)
{
	Answer(admin, Hk::Message::MsgU(text));
}

static void FMsg(CCmds* admin, const CharacterName& player, const Text& xml)
{
	Answer(admin, Hk::Message::FMsg(player, xml));
}

static void FMsgS(CCmds* admin, const Nickname<GameList::Systems>& system, const Text& xml)
{
	uint systemId = 0;
	pub::GetSystemID(systemId, wstos(system).c_str());
	if (!systemId)
	{
		admin->PrintError(Error::InvalidSystem);
		return;
	}

	Answer(admin, Hk::Message::FMsgS(systemId, xml));
}

static void FMsgU(CCmds* admin, const Text& xml)
{
	Answer(admin, Hk::Message::FMsgU(xml));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Cargo
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void EnumCargo(CCmds* admin, const CharacterName& player)
{
	int holdSize = 0;
	const auto cargo = Hk::Player::EnumCargo(player, holdSize);
	if (HasFailed(admin, cargo))
		return;

	admin->Print(std::format("remainingholdsize={}", holdSize), std::format("There is room for {} more.", holdSize));
	for (const auto& item : cargo.value())
	{
		if (item.bMounted)
			continue;

		const auto* good = GoodList::find_by_id(item.iArchId);
		admin->Print(std::format("id={} archid={} count={} mission={}", item.iId, item.iArchId, item.iCount, item.bMission ? 1 : 0),
		    std::format("ID {}: {} x {}{}",
		        item.iId,
		        item.iCount,
		        good ? wstos(Hk::Message::GetWStringFromIdS(good->iIdSName)) : std::to_string(item.iArchId),
		        item.bMission ? " (for a mission)" : ""));
	}

	admin->Ok();
}

static void AddCargo(CCmds* admin, const CharacterName& player, const Nickname<GameList::Goods>& good, uint count, std::optional<uint> mission)
{
	Answer(admin, Hk::Player::AddCargo(player, good, static_cast<int>(count), mission.value_or(0) != 0));
}

static void RemoveCargo(CCmds* admin, const CharacterName& player, uint id, uint count)
{
	Answer(admin, Hk::Player::RemoveCargo(player, static_cast<ushort>(id), static_cast<int>(count)));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Characters
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void Rename(CCmds* admin, const CharacterName& player, const std::wstring& newName)
{
	Answer(admin, Hk::Player::Rename(player, newName, false));
}

static void DeleteChar(CCmds* admin, const CharacterName& player)
{
	Answer(admin, Hk::Player::Rename(player, L"", true));
}

static void ReadCharFile(CCmds* admin, const CharacterName& player)
{
	const auto lines = Hk::Player::ReadCharFile(player);
	if (HasFailed(admin, lines))
		return;

	for (const auto& line : lines.value())
		admin->Print(wstos(line));

	admin->Ok();
}

static void WriteCharFile(CCmds* admin, const CharacterName& player, const Text& data)
{
	Answer(admin, Hk::Player::WriteCharFile(player, data));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Information
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void GetClientID(CCmds* admin, const CharacterName& player)
{
	if (const auto client = Hk::Client::GetClientIdFromCharName(player); !HasFailed(admin, client))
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
		if (const auto player = Hk::Admin::GetPlayerInfo(*name, false); !HasFailed(admin, player))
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

static void GetAccountDirName(CCmds* admin, const CharacterName& player)
{
	const auto account = Hk::Client::GetAccountByCharName(player);
	if (HasFailed(admin, account))
		return;

	const auto folder = wstos(Hk::Client::GetAccountDirName(account.value()));
	admin->Print(std::format("dirname={}\nOK", folder), std::format("The folder of the account is {}.", folder));
}

static void GetCharFileName(CCmds* admin, const CharacterName& player)
{
	if (const auto fileName = Hk::Client::GetCharFileName(player); !HasFailed(admin, fileName))
		admin->Print(std::format("filename={}", wstos(fileName.value())), std::format("The file of {} is {}.fl.", wstos(player), wstos(fileName.value())));
}

static void GetGroupMembers(CCmds* admin, const CharacterName& player)
{
	const auto members = Hk::Player::GetGroupMembers(player);
	if (HasFailed(admin, members))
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
	if (HasFailed(admin, account))
		return;

	if (Hk::Client::GetClientIdFromAccount(account.value()).has_error())
		admin->Print("onserver=noOK\n", std::format("{} is not online.", wstos(player)));
	else
		admin->Print("onserver=yesOK\n", std::format("{} is online.", wstos(player)));
}

static void SaveChar(CCmds* admin, const CharacterName& player)
{
	Answer(admin, Hk::Player::SaveChar(player));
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

static void ServerInfo(CCmds* admin)
{
	const uint seconds = Hk::Time::GetUptimeInSeconds();
	const uint minutes = seconds / 60;
	const uint hours = minutes / 60;
	const uint days = hours / 24;
	const auto load = CoreGlobals::c()->serverLoadInMs;
	const bool hasNpcs = !CoreGlobals::c()->disableNpcs;

	admin->Print(
	    std::format("serverload={} npcspawn={} uptime={}:{}:{}:{}\nOK\n", load, hasNpcs ? "enabled" : "disabled", days, hours % 24, minutes % 60, seconds % 60),
	    std::format("The load is {} ms. {}The server has been running for {} days, {} hours and {} minutes.",
	        load,
	        hasNpcs ? "" : "There are no NPCs now. ",
	        days,
	        hours % 24,
	        minutes % 60));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Settings
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void GetReservedSlot(CCmds* admin, const CharacterName& player)
{
	const auto reservedSlot = Hk::Player::GetReservedSlot(player);
	if (HasFailed(admin, reservedSlot))
		return;

	admin->Print(std::format("reservedslot={}\nOK\n", reservedSlot.value() ? "yes" : "no"),
	    std::format("{} {} a reserved slot.", wstos(player), reservedSlot.value() ? "has" : "does not have"));
	admin->Ok();
}

static void SetReservedSlot(CCmds* admin, const CharacterName& player, uint value)
{
	Answer(admin, Hk::Player::SetReservedSlot(player, value != 0));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Plugins
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void ListPlugins(CCmds* admin)
{
	for (const auto& data : PluginManager::ir())
		admin->Print(std::format("{} ({}) - {}", data->name, data->shortName, !data->paused ? "running" : "paused"));

	admin->Ok();
}

static void LoadPlugins(CCmds* admin)
{
	PluginManager::i()->loadAll(false, admin);
	admin->Ok();
}

static void LoadPlugin(CCmds* admin, const Text& fileName)
{
	PluginManager::i()->load(fileName, admin, false);
	admin->Ok();
}

static void ReloadPlugin(CCmds* admin, const Text& shortName)
{
	const auto unloadedPlugin = PluginManager::i()->unload(wstos(shortName));
	if (HasFailed(admin, unloadedPlugin))
		return;

	PluginManager::i()->load(unloadedPlugin.value(), admin, false);
	admin->Ok();
}

static void UnloadPlugin(CCmds* admin, const Text& shortName)
{
	if (!HasFailed(admin, PluginManager::i()->unload(wstos(shortName))))
		admin->Ok();
}

static void EnablePlugin(CCmds* admin, const Text& fileName)
{
	PluginManager::setLoadedOnStart(fileName, true);
	if (!PluginManager::i()->find(fileName))
		PluginManager::i()->load(fileName, admin, false);
	admin->Ok();
}

static void DisablePlugin(CCmds* admin, const Text& fileName)
{
	PluginManager::setLoadedOnStart(fileName, false);
	if (const auto plugin = PluginManager::i()->find(fileName); plugin && !plugin->mayUnload)
		admin->Print("This plugin stays loaded until the server starts again.");
	else if (plugin && HasFailed(admin, PluginManager::i()->unload(plugin->shortName)))
		return;
	admin->Ok();
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Superadmin
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static void GetAdmin(CCmds* admin, const CharacterName& player)
{
	if (const auto rights = Hk::Admin::GetAdmin(player); !HasFailed(admin, rights))
		admin->Print(std::format("rights={}\nOK\n", wstos(rights.value())), std::format("{} has the rights {}.", wstos(player), wstos(rights.value())));
}

static void SetAdmin(CCmds* admin, const CharacterName& player, const Text& rights)
{
	Answer(admin, Hk::Admin::SetAdmin(player, rights));
}

static void DelAdmin(CCmds* admin, const CharacterName& player)
{
	Answer(admin, Hk::Admin::DelAdmin(player));
}

/** Chase a player. Only works in system as you'd need a client hook to do across system */
static void Chase(CCmds* admin, const CharacterName& player)
{
	const auto adminInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
	if (HasFailed(admin, adminInfo))
		return;

	const auto target = Hk::Admin::GetPlayerInfo(player, false);
	if (target.has_error() || target.value().ship == 0)
	{
		admin->Fail("The player is not in space.");
		return;
	}

	if (target.value().iSystem != adminInfo.value().iSystem)
	{
		admin->Fail("The player has to be in the same system as you.");
		return;
	}

	Vector pos {};
	Matrix ornt {};
	pub::SpaceObj::GetLocation(target.value().ship, pos, ornt);
	pos.y += 100;

	Hk::Player::RelocateClient(adminInfo.value().client, pos, ornt);
}

/** Pull a player to you. Only works in system as you'd need a client hook to move their system **/
static void Pull(CCmds* admin, const CharacterName& player)
{
	const auto adminInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
	if (HasFailed(admin, adminInfo))
		return;

	if (adminInfo.value().ship == 0)
	{
		admin->Fail("You have to be in space.");
		return;
	}

	const auto target = Hk::Admin::GetPlayerInfo(player, false);
	if (target.has_error() || target.value().ship == 0)
	{
		admin->Fail("The player is not in space.");
		return;
	}

	if (target.value().iSystem != adminInfo.value().iSystem)
	{
		admin->Fail("The player has to be in the same system as you.");
		return;
	}

	Vector pos {};
	Matrix ornt {};
	pub::SpaceObj::GetLocation(adminInfo.value().ship, pos, ornt);
	pos.y += 400;

	Hk::Player::RelocateClient(target.value().client, pos, ornt);
	admin->Ok();
}

/** Move to location */
static void Move(CCmds* admin, float x, float y, float z)
{
	const auto adminInfo = Hk::Admin::GetPlayerInfo(admin->GetAdminName(), false);
	if (HasFailed(admin, adminInfo))
		return;

	Vector pos {};
	Matrix rot {};
	pub::SpaceObj::GetLocation(adminInfo.value().ship, pos, rot);
	pos.x = x;
	pos.y = y;
	pos.z = z;
	admin->Print(std::format("Moving to {:.2f} {:.2f} {:.2f}", pos.x, pos.y, pos.z));
	Hk::Player::RelocateClient(adminInfo.value().client, pos, rot);
}

static void Shutdown(CCmds* admin, std::optional<uint> minutes)
{
	if (minutes.value_or(0) == 0)
	{
		admin->Print("Shutting down Server", "The server shuts down now.");
		ShutdownTimer::ShutDownNow();
		return;
	}

	ShutdownTimer::Start(*minutes);
	admin->Print(std::format("The server shuts down in {} minutes. cancelshutdown stops this.", *minutes));
	admin->Ok();
}

static void CancelShutdown(CCmds* admin)
{
	if (ShutdownTimer::Cancel())
		admin->Ok();
	else
		admin->Fail("The server is not about to shut down.");
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Table
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool HasRight(const CCmds* admin, const Command& command)
{
	// RIGHT_SUPERADMIN is every right at once, so all the bits have to be there and not just one of them.
	return (admin->rights & command.right) == command.right;
}

static void Help(CCmds* admin)
{
	CallPluginsBefore(HookedCall::FLHook__AdminCommand__Help, admin);

	for (const auto* command : GetAdminCommands())
	{
		if (HasRight(admin, *command) && !command->isOnlyForPrograms)
			admin->Print(wstos(command->Syntax()));
	}

	CallPluginsAfter(HookedCall::FLHook__AdminCommand__Help, admin);

	admin->Ok();
}

const std::vector<Command> coreAdminCommands = {
    AdminCommand(RIGHT_CASH, L"getcash", L"<player>", GetCash, L"Shows how many credits a character has."),
    AdminCommand(RIGHT_CASH, L"setcash", L"<player> <amount>", SetCash, L"Sets how many credits a character has."),
    AdminCommand(RIGHT_CASH, L"addcash", L"<player> <amount>", AddCash, L"Gives credits to a character."),
    AdminCommand(RIGHT_KICKBAN, L"kick", L"<player> [reason]", Kick, L"Disconnects a player from the server."),
    CannotBeUndone(AdminCommand(RIGHT_KICKBAN, L"ban", L"<player>", Ban, L"Bans the account of a character, and kicks the player.")),
    AdminCommand(RIGHT_KICKBAN, L"tempban", L"<player> <minutes>", TempBan, L"Bans the account of a character for some minutes, and kicks the player."),
    AdminCommand(RIGHT_KICKBAN, L"unban", L"<player>", Unban, L"Lifts the ban of an account."),
    AdminCommand(RIGHT_BEAMKILL, L"beam", L"<player> <base>", Beam, L"Moves a player to a base."),
    CannotBeUndone(AdminCommand(RIGHT_BEAMKILL, L"kill", L"<player>", Kill, L"Destroys the ship of a player.")),
    CannotBeUndone(AdminCommand(RIGHT_REPUTATION, L"resetrep", L"<player>", ResetRep, L"Sets the reputation of a character back to that of a new one.")),
    AdminCommand(
        RIGHT_REPUTATION, L"setrep", L"<player> <faction> <value>", SetRep, L"Sets how much a faction likes a character, from -1 (hostile) to 1 (friendly)."),
    AdminCommand(RIGHT_REPUTATION, L"getrep", L"<player> <faction>", GetRep, L"Shows how much a faction likes a character, from -1 (hostile) to 1 (friendly)."),
    AdminCommand(RIGHT_MSG, L"msg", L"<player> <text>", Msg, L"Sends a message to a player."),
    AdminCommand(RIGHT_MSG, L"msgs", L"<system> <text>", MsgS, L"Sends a message to everyone in a system."),
    AdminCommand(RIGHT_MSG, L"msgu", L"<text>", MsgU, L"Sends a message to everyone on the server."),
    AdminCommand(RIGHT_MSG, L"fmsg", L"<player> <xmltext>", FMsg, L"Sends a message in the XML format of the game, for example with colors, to a player."),
    AdminCommand(RIGHT_MSG, L"fmsgs", L"<system> <xmltext>", FMsgS, L"Sends a message in the XML format of the game to everyone in a system."),
    AdminCommand(RIGHT_MSG, L"fmsgu", L"<xmltext>", FMsgU, L"Sends a message in the XML format of the game to everyone on the server."),
    AdminCommand(RIGHT_CARGO, L"enumcargo", L"<player>", EnumCargo, L"Lists the cargo of a character, with the IDs that removecargo needs."),
    AdminCommand(RIGHT_CARGO, L"addcargo", L"<player> <good> <count> [mission]", AddCargo,
        L"Puts goods or equipment into the cargo hold of a character. With 1 as the last value, it is cargo of a mission."),
    AdminCommand(
        RIGHT_CARGO, L"removecargo", L"<player> <id> <count>", RemoveCargo, L"Removes something from the cargo hold of a character. enumcargo shows the IDs."),
    AdminCommand(RIGHT_CHARACTERS, L"rename", L"<player> <new name>", Rename, L"Gives a character a new name. The player is kicked if they are online."),
    CannotBeUndone(AdminCommand(RIGHT_CHARACTERS, L"deletechar", L"<player>", DeleteChar, L"Deletes a character.")),
    AdminCommand(RIGHT_CHARACTERS, L"readcharfile", L"<player>", ReadCharFile, L"Shows the file of a character."),
    CannotBeUndone(AdminCommand(RIGHT_CHARACTERS, L"writecharfile", L"<player> <data>", WriteCharFile, L"Replaces the file of a character.")),
    AdminCommand(RIGHT_OTHER, L"getclientid", L"<player>", GetClientID, L"Shows the client ID of a player."),
    AdminCommand(RIGHT_OTHER, {L"players", L"getplayers", L"getplayerinfo"}, L"[player]", ShowPlayers<PrintPlayer>,
        L"Lists the players with their IDs, where they are, and their connections, or only one player."),
    OnlyForPrograms(AdminCommand(RIGHT_OTHER, {L"xgetplayers", L"xgetplayerinfo"}, L"[player]", ShowPlayers<PrintPlayerInOldForm>, L"")),
    OnlyForPrograms(AdminCommand(RIGHT_OTHER, L"getplayerids", L"", GetPlayerIds, L"")),
    AdminCommand(RIGHT_OTHER, L"getaccountdirname", L"<player>", GetAccountDirName, L"Shows the folder of the account of a character."),
    AdminCommand(RIGHT_OTHER, L"getcharfilename", L"<player>", GetCharFileName, L"Shows the name of the file of a character."),
    AdminCommand(RIGHT_OTHER, L"getgroupmembers", L"<player>", GetGroupMembers, L"Lists the group that a player is in."),
    AdminCommand(RIGHT_OTHER, L"isonserver", L"<player>", IsOnServer, L"Shows whether a player is online."),
    AdminCommand(RIGHT_OTHER, L"savechar", L"<player>", SaveChar, L"Saves a character now."),
    AdminCommand(RIGHT_OTHER, L"moneyfixlist", L"", MoneyFixList, L"Lists the players whose credits still have to be corrected."),
    AdminCommand(RIGHT_OTHER, L"serverinfo", L"", ServerInfo, L"Shows the load of the server, whether there are NPCs, and how long it has been running."),
    AdminCommand(RIGHT_SETTINGS, L"getreservedslot", L"<player>", GetReservedSlot, L"Shows whether a character can join even if the server is full."),
    AdminCommand(RIGHT_SETTINGS, L"setreservedslot", L"<player> <value>", SetReservedSlot,
        L"Decides whether a character can join even if the server is full: 1 for yes, 0 for no."),
    AdminCommand(RIGHT_PLUGINS, L"listplugins", L"", ListPlugins, L"Lists the plugins that are loaded."),
    AdminCommand(RIGHT_PLUGINS, L"loadplugins", L"", LoadPlugins, L"Loads all plugins in the folder that are not loaded yet."),
    AdminCommand(RIGHT_PLUGINS, L"loadplugin", L"<plugin filename>", LoadPlugin, L"Loads a plugin."),
    AdminCommand(RIGHT_PLUGINS, L"reloadplugin", L"<plugin shortname>", ReloadPlugin, L"Unloads a plugin and loads it again, for example to use new settings."),
    AdminCommand(RIGHT_PLUGINS, L"unloadplugin", L"<plugin shortname>", UnloadPlugin, L"Unloads a plugin until the server starts again."),
    AdminCommand(RIGHT_PLUGINS, L"enableplugin", L"<plugin filename>", EnablePlugin, L"Loads a plugin, now and each time the server starts."),
    AdminCommand(RIGHT_PLUGINS, L"disableplugin", L"<plugin filename>", DisablePlugin, L"Unloads a plugin, and no longer loads it when the server starts."),
    AdminCommand(RIGHT_SUPERADMIN, L"getadmin", L"<player>", GetAdmin, L"Shows the rights of an admin."),
    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"setadmin", L"<player> <rights>", SetAdmin,
        L"Makes a player an admin with these rights, separated by commas, for example superadmin or cash,kickban.")),
    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"deladmin", L"<player>", DelAdmin, L"Takes all rights from an admin.")),
    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"chase", L"<player>", Chase, L"Moves you to a player in the same system.")),
    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"pull", L"<player>", Pull, L"Moves a player in the same system to you.")),
    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"move", L"<x> <y> <z>", Move, L"Moves you to another place in the same system.")),
    CannotBeUndone(AdminCommand(RIGHT_SUPERADMIN, L"shutdown", L"[minutes]", Shutdown,
        L"Saves and kicks all players, and shuts the server down. With a number of minutes, it warns the players and waits that long.")),
    AdminCommand(RIGHT_SUPERADMIN, L"cancelshutdown", L"", CancelShutdown, L"Stops a shutdown that is still waiting."),
    AdminCommand(RIGHT_NOTHING, L"help", L"", Help, L"Lists the commands that you can use."),
};

void AdminCmd_Process(CCmds* admin, const std::wstring& text)
{
	const auto end = std::min(text.find(L' '), text.size());
	auto name = text.substr(0, end);

	// Programs can write "kick$ 5" for the player with the ID 5, and "kick& Bo" for a part of a name
	auto search = admin->IsProgram() ? PlayerSearch::Name : PlayerSearch::Any;
	if (name.ends_with(L'$') || name.ends_with(L'&'))
	{
		search = name.back() == L'$' ? PlayerSearch::Id : PlayerSearch::Any;
		name.pop_back();
	}

	const auto* command = FindCommand(GetAdminCommands(), name).command;
	if (!command)
		admin->Fail(std::format("There is no command {}. help lists all commands.", wstos(name)));
	else if (!HasRight(admin, *command))
		admin->Fail("You don't have the right to use this command.");
	else if (const auto mistake = RunCommand(*command, text.substr(end), 0, admin, search); !mistake.empty())
		admin->Fail(wstos(mistake));
}
