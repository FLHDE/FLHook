#include "Global.hpp"
#include <refl.hpp>

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// setting variables

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

std::string FLHookConfig::File()
{
	return "FLHook.json";
}

void LoadSettings()
{
	auto config = Serializer::JsonToObject<FLHookConfig>();

	if (!config.socket.encryptionKey.empty())
	{
		config.socket.bfCTX = std::make_shared<BLOWFISH_CTX>();
		Blowfish_Init(config.socket.bfCTX.get(),
		    reinterpret_cast<unsigned char*>(config.socket.encryptionKey.data()),
		    static_cast<int>(config.socket.encryptionKey.length()));
	}

	// NoPVP
	config.general.noPVPSystemsHashed.clear();
	for (const auto& system : config.general.noPVPSystems)
	{
		uint systemId = 0;
		pub::GetSystemID(systemId, system.c_str());
		config.general.noPVPSystemsHashed.emplace_back(systemId);
	}

	// No Beam Bases
	config.general.noBeamBasesHashed.clear();
	for (const auto& base : config.general.noBeamBases)
	{
		config.general.noBeamBasesHashed.emplace_back(CreateID(base.c_str()));
	}

	auto ptr = std::make_unique<FLHookConfig>(config);
	FLHookConfig::i(&ptr);
}

REFL_AUTO(type(FLHookConfig::General),
    field(openWindow, AttrName("Use this window"),
        AttrHelp("Opens this window to control the server. Without it, FLHook opens a console, where commands can be typed.")),
    field(antiDockKill, AttrName("Protection after undocking"),
        AttrHelp("How long players can't be hurt after undocking, in milliseconds. They can't hurt others during this time either.")),
    field(antiF1, AttrName("Delay after F1"), AttrHelp("How long ships stay in space when players press F1 to leave, in milliseconds.")),
    field(changeCruiseDisruptorBehaviour, AttrName("Cruise disruptors only stop cruise"),
        AttrHelp("Cruise disruptors only have an effect on ships that are in cruise.")),
    field(debugMode, AttrHelp("Writes more to the console and to the log, to find mistakes.")),
    field(disableCharfileEncryption, AttrName("Don't encrypt characters"), AttrHelp("Saves characters so that they can be read with a text editor.")),
    field(disconnectDelay, AttrName("Delay after disconnecting"), AttrHelp("How long ships stay in space when players disconnect, in milliseconds.")),
    field(disableNPCSpawns, AttrName("Maximum load for NPCs"),
        AttrHelp("No new NPCs appear while the load of the server is higher than this, in milliseconds. 0 switches it off.")),
    field(localTime, AttrHelp("Shows players the time of the server's clock instead of UTC.")),
    field(maxGroupSize, AttrName("Maximum group size"), AttrHelp("The most players in a group.")),
    field(persistGroup, AttrName("Keep groups"), AttrHelp("Players stay in their group when they switch to another character.")),
    field(reservedSlots, AttrHelp("How many places on the server are only for players with a reserved slot.")),
    field(torpMissileBaseDamageMultiplier, AttrName("Damage of missiles to bases"),
        AttrHelp("The damage that missiles and torpedoes do to bases is multiplied by this.")),
    field(logPerformanceTimers, AttrName("Log what is slow"), AttrHelp("Writes to the log if something in FLHook takes too long.")),
    field(tempBansEnabled, AttrName("Allow temporary bans"), AttrHelp("Allows bans that end after some time.")),
    field(chatSuppressList, AttrName("Hidden chat messages"), AttrHelp("Messages that start with one of these are not sent to the other players.")),
    field(noPVPSystems, AttrName("Peaceful systems"), AttrPick(GameList::Systems), AttrHelp("Players can't hurt each other in these systems.")),
    field(antiBaseIdle, AttrName("Maximum idle time on bases"),
        AttrHelp("Players who do nothing on a base for this long are kicked, in seconds. 0 switches it off.")),
    field(antiCharMenuIdle, AttrName("Maximum time in character selection"),
        AttrHelp("Players who stay in the character selection for this long are kicked, in seconds. 0 switches it off.")),
    field(noBeamBases, AttrName("No beaming to bases"), AttrPick(GameList::Bases), AttrHelp("Players can't be beamed to these bases.")));
REFL_AUTO(type(FLHookConfig::Plugins),
    field(loadAllPlugins, AttrHelp("Loads all plugins when the server starts, except those in the list. Without this, only those in the list are loaded.")),
    field(plugins, AttrHelp("The files of the plugins, without .dll. The Plugins tab changes this list for you.")));
REFL_AUTO(type(FLHookConfig::Socket), field(activated, AttrHelp("Lets other programs control the server through the ports below.")),
    field(port, AttrName("Port for text"), AttrHelp("The port for programs that send text in ASCII.")),
    field(wPort, AttrName("Port for Unicode text"), AttrHelp("The port for programs that send text in Unicode.")),
    field(ePort, AttrName("Port for encrypted text"), AttrHelp("The port for programs that send encrypted text in ASCII.")),
    field(eWPort, AttrName("Port for encrypted Unicode text"), AttrHelp("The port for programs that send encrypted text in Unicode.")),
    field(encryptionKey, AttrHelp("The key for the encrypted ports.")),
    field(passRightsMap, AttrName("Passwords"), AttrColumns("Password", "Rights"),
        AttrHelp("The passwords for this, and what each allows. These are the same rights as with .setadmin, for example superadmin.")));
REFL_AUTO(type(FLHookConfig::MessageStyles), field(echo, AttrHelp("The commands that players have typed.")),
    field(userCommands, AttrHelp("The answers to commands of players.")), field(adminCommands, AttrHelp("The answers to commands of admins in the game.")),
    field(deaths, AttrHelp("Messages about deaths.")), field(deathsInSystem, AttrHelp("Messages about deaths for the players in the same system.")),
    field(kick, AttrHelp("What players see before they are kicked.")));
REFL_AUTO(type(FLHookConfig::DeathMessages), field(killedByAdmin, AttrHelp("%victim is replaced with the name of the player.")),
    field(killedByPlayer, AttrHelp("%victim, %killer and %type, which is for example Gun or Mine, are replaced.")),
    field(killedByNpc, AttrHelp("%victim and %type are replaced.")), field(killedByOwnWeapon, AttrHelp("%victim and %type are replaced.")),
    field(suicide, AttrHelp("For everything else, such as flying into a sun. %victim is replaced.")));
REFL_AUTO(type(FLHookConfig::Message),
    field(defaultLocalChat, AttrName("Chat is local"), AttrHelp("What players write goes to those nearby instead of to the whole system.")),
    field(echoCommands, AttrHelp("Players see the commands that they have typed.")),
    field(suppressInvalidCommands, AttrName("Hide unknown commands"), AttrHelp("Commands that don't exist are not shown to the other players.")),
    field(dieMsg, AttrName("Death messages"), AttrHelp("Shows a message when a player dies.")),
    field(dockingMessages, AttrHelp("Tells players within 15K that someone is docking.")),
    field(kickMessage, AttrHelp("What players see before they are kicked. %reason is replaced.")),
    field(kickDelay, AttrHelp("How long they see it, in milliseconds.")), field(styles, AttrHelp("What messages look like.")),
    field(deaths, AttrName("Death message texts"), AttrHelp("What messages about deaths say. An empty text switches the message off.")));
REFL_AUTO(type(FLHookConfig::UserCommands),
    field(userCmdSetDieMsg, AttrName("Choose death messages"), AttrHelp("Lets players choose which messages about deaths they see, with /set diemsg.")),
    field(userCmdSetDieMsgSize, AttrName("Choose size of death messages"), AttrHelp("Lets players choose the size of these messages, with /set diemsgsize.")),
    field(userCmdSetChatFont, AttrName("Choose chat font"), AttrHelp("Lets players choose the font of the chat, with /set chatfont.")),
    field(userCmdIgnore, AttrName("Ignore players"), AttrHelp("Lets players ignore other players.")),
    field(userCmdHelp, AttrName("Help"), AttrHelp("Lets players use /help.")),
    field(userCmdMaxIgnoreList, AttrName("Maximum ignored players"), AttrHelp("How many players someone can ignore.")));
REFL_AUTO(type(FLHookConfig::Bans),
    field(banAccountOnMatch, AttrName("Also ban the account"),
        AttrHelp("Bans the account too if the IP address is in the list below, and doesn't only kick the player.")),
    field(
        banWildcardsAndIPs, AttrName("Banned IPs"), AttrHelp("Players with one of these IP addresses are kicked. * stands for anything, for example 10.0.*.")));
REFL_AUTO(type(FLHookConfig::Callsign), field(allowedFormations, AttrPick(GameList::Formations), AttrHelp("The names of formations that players can get.")),
    field(disableRandomisedFormations, AttrName("Always Alpha 1-1"), AttrHelp("NPCs call every player Alpha 1-1.")),
    field(disableUsingAffiliationForCallsign, AttrName("Always Freelancer"),
        AttrHelp("NPCs call all players Freelancer instead of using the name of their faction.")));
REFL_AUTO(type(FLHookConfig::TimeOfDay), field(hour, AttrMax {23u}, AttrHelp("From 0 to 23.")), field(minute, AttrMax {59u}, AttrHelp("From 0 to 59.")));
REFL_AUTO(type(FLHookConfig::Restarts),
    field(times, AttrHelp("By the clock of the computer. FLHook only closes the server, so a script or a service has to start it again.")),
    field(warningTime, AttrMin {1u}, AttrHelp("How long before a restart the players are warned for the first time, in minutes.")));
REFL_AUTO(type(FLHookConfig), field(general, AttrHelp("Settings of FLHook itself.")),
    field(plugins, AttrHelp("Which plugins are loaded when the server starts.")), field(socket, AttrHelp("For programs that control the server from outside.")),
    field(messages, AttrHelp("Chat and messages.")), field(userCommands, AttrHelp("Which commands players can use.")),
    field(bans, AttrHelp("Who can't join the server.")), field(callsign, AttrHelp("What NPCs call the players on the radio.")),
    field(restarts, AttrName("Daily restarts"), AttrHelp("When the server restarts by itself.")));

void SaveSettings()
{
	Serializer::SaveToJson(*FLHookConfig::i());
}

SettingInfo DescribeSettings()
{
	return Serializer::Describe<FLHookConfig>();
}
