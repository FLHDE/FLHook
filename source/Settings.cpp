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
    field(openWindow, AttrHelp("Opens this window to control the server. Without it, FLHook opens a console, where commands can be typed.")),
    field(antiDockKill, AttrHelp("How long players can't be hurt after undocking, in milliseconds. They can't hurt others during this time either.")),
    field(antiF1, AttrHelp("How long ships stay in space when players press F1 to leave, in milliseconds.")),
    field(changeCruiseDisruptorBehaviour, AttrHelp("Cruise disruptors only have an effect on ships that are in cruise.")),
    field(debugMode, AttrHelp("Writes more to the console and to the log, to find mistakes.")),
    field(disableCharfileEncryption, AttrHelp("Saves characters so that they can be read with a text editor.")),
    field(disconnectDelay, AttrHelp("How long ships stay in space when players disconnect, in milliseconds.")),
    field(disableNPCSpawns, AttrHelp("No new NPCs appear while the load of the server is higher than this, in milliseconds. 0 switches it off.")),
    field(localTime, AttrHelp("Shows players the time of the server's clock instead of UTC.")), field(maxGroupSize, AttrHelp("The most players in a group.")),
    field(persistGroup, AttrHelp("Players stay in their group when they switch to another character.")),
    field(reservedSlots, AttrHelp("How many places on the server are only for players with a reserved slot.")),
    field(torpMissileBaseDamageMultiplier, AttrHelp("The damage that missiles and torpedoes do to bases is multiplied by this.")),
    field(logPerformanceTimers, AttrHelp("Writes to the log if something in FLHook takes too long.")),
    field(tempBansEnabled, AttrHelp("Allows bans that end after some time.")),
    field(chatSuppressList, AttrHelp("Messages that start with one of these are not sent to the other players.")),
    field(noPVPSystems, AttrPick(GameList::Systems), AttrHelp("Players can't hurt each other in these systems.")),
    field(antiBaseIdle, AttrHelp("Players who do nothing on a base for this long are kicked, in seconds. 0 switches it off.")),
    field(antiCharMenuIdle, AttrHelp("Players who stay in the character selection for this long are kicked, in seconds. 0 switches it off.")),
    field(noBeamBases, AttrPick(GameList::Bases), AttrHelp("Players can't be beamed to these bases.")));
REFL_AUTO(type(FLHookConfig::Plugins),
    field(loadAllPlugins, AttrHelp("Loads all plugins when the server starts, except those in the list. Without this, only those in the list are loaded.")),
    field(plugins, AttrHelp("The files of the plugins, without .dll. The Plugins tab changes this list for you.")));
REFL_AUTO(type(FLHookConfig::Socket), field(activated, AttrHelp("Lets other programs control the server through the ports below.")),
    field(port, AttrHelp("The port for programs that send text in ASCII.")), field(wPort, AttrHelp("The port for programs that send text in Unicode.")),
    field(ePort, AttrHelp("The port for programs that send encrypted text in ASCII.")),
    field(eWPort, AttrHelp("The port for programs that send encrypted text in Unicode.")), field(encryptionKey, AttrHelp("The key for the encrypted ports.")),
    field(passRightsMap, AttrHelp("The passwords, and what each allows, for example superadmin.")));
REFL_AUTO(type(FLHookConfig::MsgStyle), field(msgEchoStyle, AttrHelp("How commands look that players have typed, as a number for the TRA tag.")),
    field(deathMsgStyle, AttrHelp("How messages about deaths look, as a number for the TRA tag.")),
    field(deathMsgStyleSys, AttrHelp("How messages about deaths look in the system where they happened, as a number for the TRA tag.")),
    field(kickMsgPeriod, AttrHelp("How long players see why they are kicked, in milliseconds.")),
    field(kickMsg, AttrHelp("What players see before they are kicked. %reason is replaced.")),
    field(userCmdStyle, AttrHelp("How answers to commands of players look, as a number for the TRA tag.")),
    field(adminCmdStyle, AttrHelp("How answers to commands of admins look, as a number for the TRA tag.")),
    field(deathMsgTextAdminKill, AttrHelp("The message if an admin killed the player.")),
    field(deathMsgTextPlayerKill, AttrHelp("The message if another player did it. %victim, %killer and %type are replaced.")),
    field(deathMsgTextSelfKill, AttrHelp("The message if it was the player's own weapon.")), field(deathMsgTextNPC, AttrHelp("The message if an NPC did it.")),
    field(deathMsgTextSuicide, AttrHelp("The message for everything else, such as flying into a sun.")));
REFL_AUTO(type(FLHookConfig::Message), field(msgStyle, AttrHelp("What messages say and how they look.")),
    field(defaultLocalChat, AttrHelp("What players write goes to those nearby instead of to the whole system.")),
    field(echoCommands, AttrHelp("Players see the commands that they have typed.")),
    field(suppressInvalidCommands, AttrHelp("Commands that don't exist are not shown to the other players.")),
    field(dieMsg, AttrHelp("Shows a message when a player dies.")), field(dockingMessages, AttrHelp("Tells players within 15K that someone is docking.")));
REFL_AUTO(type(FLHookConfig::UserCommands), field(userCmdSetDieMsg, AttrHelp("Lets players choose which messages about deaths they see, with /set diemsg.")),
    field(userCmdSetDieMsgSize, AttrHelp("Lets players choose the size of these messages, with /set diemsgsize.")),
    field(userCmdSetChatFont, AttrHelp("Lets players choose the font of the chat, with /set chatfont.")),
    field(userCmdIgnore, AttrHelp("Lets players ignore other players.")), field(userCmdHelp, AttrHelp("Lets players use /help.")),
    field(userCmdMaxIgnoreList, AttrHelp("How many players someone can ignore.")));
REFL_AUTO(type(FLHookConfig::Bans),
    field(banAccountOnMatch, AttrHelp("Bans the account too if the IP address is in the list below, and doesn't only kick the player.")),
    field(banWildcardsAndIPs, AttrHelp("Players with one of these IP addresses are kicked. * stands for anything, for example 10.0.*.")));
REFL_AUTO(type(FLHookConfig::Callsign), field(allowedFormations, AttrHelp("The names of formations that players can get, from 1 (Alpha) to 29 (Yanagi).")),
    field(disableRandomisedFormations, AttrHelp("NPCs call every player Alpha 1-1.")),
    field(disableUsingAffiliationForCallsign, AttrHelp("NPCs call all players Freelancer instead of using the name of their faction.")));
REFL_AUTO(type(FLHookConfig), field(general, AttrHelp("Settings of FLHook itself.")),
    field(plugins, AttrHelp("Which plugins are loaded when the server starts.")), field(socket, AttrHelp("For programs that control the server from outside.")),
    field(messages, AttrHelp("Chat and messages.")), field(userCommands, AttrHelp("Which commands players can use.")),
    field(bans, AttrHelp("Who can't join the server.")), field(callsign, AttrHelp("What NPCs call the players on the radio.")));

void SaveSettings()
{
	Serializer::SaveToJson(*FLHookConfig::i());
}

SettingInfo DescribeSettings()
{
	return Serializer::Describe<FLHookConfig>();
}
