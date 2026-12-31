#pragma once

// The settings in FLHook.json

#include <FLHook/Admin/Blowfish.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Serialization/Serializer.hpp>
#include <FLHook/Serialization/SettingTypes.hpp>
#include <FLHook/Singleton.hpp>
#include <FLHook/Types.hpp>

#include <map>
#include <memory>
#include <string>
#include <vector>

/** @brief The settings of FLHook itself, from FLHook.json. */
struct DLL FLHookConfig final : Reflectable, Singleton<FLHookConfig>
{
	std::string File() override;

	/** @brief Settings that don't belong to any of the other groups. */
	struct General final : Reflectable
	{
		bool openWindow = true;
		SETTING(
		    openWindow, "Opens this window to control the server. Without it, FLHook opens a console, where commands can be typed.", Title("Use this window"));

		uint antiDockKill = 4000;
		SETTING(antiDockKill, "How long players can't be hurt after undocking, in milliseconds. They can't hurt others during this time either.",
		    Title("Protection after undocking"));

		uint antiF1 = 0;
		SETTING(antiF1, "How long ships stay in space when players press F1 to leave, in milliseconds.", Title("Delay after F1"));

		bool changeCruiseDisruptorBehaviour = false;
		SETTING(
		    changeCruiseDisruptorBehaviour, "Cruise disruptors only have an effect on ships that are in cruise.", Title("Cruise disruptors only stop cruise"));

		bool debugMode = false;
		SETTING(debugMode, "Writes more to the console and to the log, to find mistakes.");

		bool disableCharfileEncryption = true;
		SETTING(disableCharfileEncryption, "Saves characters so that they can be read with a text editor.", Title("Don't encrypt characters"));

		uint disconnectDelay = 0;
		SETTING(disconnectDelay, "How long ships stay in space when players disconnect, in milliseconds.", Title("Delay after disconnecting"));

		uint disableNPCSpawns = 0;
		SETTING(disableNPCSpawns, "No new NPCs appear while the load of the server is higher than this, in milliseconds. 0 switches it off.",
		    Title("Maximum load for NPCs"));

		bool localTime = false;
		SETTING(localTime, "Shows players the time of the server's clock instead of UTC.");

		uint maxGroupSize = 8;
		SETTING(maxGroupSize, "The most players in a group.", Title("Maximum group size"));

		bool persistGroup = true;
		SETTING(persistGroup, "Players stay in their group when they switch to another character.", Title("Keep groups"));

		uint reservedSlots = 0;
		SETTING(reservedSlots, "How many places on the server are only for players with a reserved slot.");

		std::vector<std::string> moreListServers = {"gun.freeport7.org"};
		SETTING(moreListServers,
		    "If players may join over the internet, the server also appears in the lists of these servers. FLServer itself only knows the one in "
		    "freelancer.ini. Used when the server starts.",
		    Title("More server lists"));

		float torpMissileBaseDamageMultiplier = 1.0f;
		SETTING(
		    torpMissileBaseDamageMultiplier, "The damage that missiles and torpedoes do to bases is multiplied by this.", Title("Damage of missiles to bases"));

		bool logPerformanceTimers = false;
		SETTING(logPerformanceTimers, "Writes to the log if something in FLHook takes too long.", Title("Log what is slow"));

		std::vector<std::wstring> disabledCommands;
		SETTING(disabledCommands,
		    "Players can't use these commands, and /help doesn't show them. For example, /bank stands for all commands that start with it.",
		    Title("Switched-off commands"), Pick(GameList::PlayerCommands));

		bool tempBansEnabled = true;
		SETTING(tempBansEnabled, "Allows bans that end after some time.", Title("Allow temporary bans"));

		std::vector<std::wstring> chatSuppressList;
		SETTING(chatSuppressList, "Messages that start with one of these are not sent to the other players.", Title("Hidden chat messages"));

		std::vector<std::string> noPVPSystems;
		SETTING(noPVPSystems, "Players can't hurt each other in these systems.", Title("Peaceful systems"), Pick(GameList::Systems));

		std::vector<uint> noPVPSystemsHashed;
		uint antiBaseIdle = 0;
		SETTING(antiBaseIdle, "Players who do nothing on a base for this long are kicked, in seconds, for example 600. 0 switches it off.",
		    Title("Maximum idle time on bases"));

		uint antiCharMenuIdle = 600;
		SETTING(antiCharMenuIdle, "Players who stay in the character selection for this long are kicked, in seconds. 0 switches it off.",
		    Title("Maximum time in character selection"));

		std::vector<std::string> noBeamBases = {"br_m_beryllium_miner",
		    "br_m_hydrocarbon_miner",
		    "br_m_niobium_miner",
		    "co_khc_copper_miner",
		    "co_khc_cobalt_miner",
		    "co_kt_hydrocarbon_miner",
		    "co_shi_h-fuel_miner",
		    "co_shi_water_miner",
		    "co_ti_water_miner",
		    "gd_gm_h-fuel_miner",
		    "gd_im_oxygen_miner",
		    "gd_im_copper_miner",
		    "gd_im_silver_miner",
		    "gd_im_water_miner",
		    "rh_m_diamond_miner",
		    "intro4_base",
		    "intro3_base",
		    "intro2_base",
		    "intro1_base",
		    "st03b_01_base",
		    "st02_01_base",
		    "st01_02_base",
		    "iw02_03_base",
		    "rh02_07_base",
		    "li04_06_base",
		    "li01_15_base"};
		SETTING(noBeamBases, "Players can't be beamed to these bases.", Title("No beaming to bases"), Pick(GameList::Bases));

		std::vector<uint> noBeamBasesHashed;
	};

	/** @brief Which plugins are loaded when the server starts. */
	struct Plugins final : Reflectable
	{
		bool loadAllPlugins = false;
		SETTING(loadAllPlugins, "Loads all plugins when the server starts, except those in the list. Without this, only those in the list are loaded.");

		// A good start for any server, see docs/installation.md. All others are in the release too, but an admin has to set them up or decide about them.
		std::vector<std::string> plugins = {"afk",
		    "anti_jump_disconnect",
		    "autobuy",
		    "bank",
		    "betting",
		    "bounty_hunt",
		    "character_restarts",
		    "chat",
		    "connection_monitor",
		    "daily_tasks",
		    "depot",
		    "friend_or_foe",
		    "hangar",
		    "kill_tracker",
		    "login_sound",
		    "mark",
		    "misc_commands",
		    "npc_control",
		    "rename",
		    "ship_customization",
		    "solar_control",
		    "tax",
		    "wardrobe",
		    "wave_defence"};
		SETTING(plugins, "The files of the plugins, without .dll. The Plugins tab changes this list for you.");
	};

	/** @brief From how far away players see NPCs. */
	struct NpcDistances final : Reflectable
	{
		float visibilityDistance = 6500;
		SETTING(visibilityDistance, "From how far away NPCs can be seen.");

		float spawnDistance = 6500;
		SETTING(spawnDistance, "How far away they appear.");

		float persistDistance = 6500;
		SETTING(persistDistance, "How far away they disappear.");
	};

	/** @brief Which mistakes of the game are corrected. */
	struct GameFixes final : Reflectable
	{
		bool syncShields = true;
		SETTING(syncShields, "Players see at once if the shield of a ship or station that comes into view is down or damaged. Otherwise it looks full.");

		bool syncEngines = true;
		SETTING(syncEngines,
		    "The server knows how fast the engine of each player runs and whether it is off, which it needs for the power of the ship. Players also see "
		    "that a ship which comes into view is in cruise.");

		bool endCruiseAtGates = true;
		SETTING(endCruiseAtGates, "Ships leave cruise when they fly into a jump gate or jump hole, and stand still when they arrive.");

		bool abortMissions = true;
		SETTING(abortMissions, "The mission of a player ends when they select another character or leave the server.");

		bool limitNanobots = true;
		SETTING(limitNanobots,
		    "If a new ship has room for fewer nanobots or shield batteries, the player gets back the price of those that are too many. Otherwise a ship that "
		    "can't have any keeps all of them.");
	};

	/** @brief What the messages of FLHook look like. */
	struct MessageStyles final : Reflectable
	{
		TextStyle echo = {static_cast<MessageColor>(0x00AA00), MessageFormat::Small};
		SETTING(echo, "The commands that players have typed.");

		TextStyle userCommands = {MessageColor::Lime, MessageFormat::Small};
		SETTING(userCommands, "The answers to commands of players.");

		TextStyle adminCommands = {MessageColor::Lime, MessageFormat::Small};
		SETTING(adminCommands, "The answers to commands of admins in the game.");

		TextStyle deaths = {static_cast<MessageColor>(0x8C1919), MessageFormat::Bold};
		SETTING(deaths, "Messages about deaths.");

		TextStyle deathsInSystem = {static_cast<MessageColor>(0xFF8000), MessageFormat::Bold};
		SETTING(deathsInSystem, "Messages about deaths for the players in the same system.");

		TextStyle kick = {MessageColor::Red, MessageFormat::Bold};
		SETTING(kick, "What players see before they are kicked.");
	};

	/** @brief What the players are told when somebody dies. */
	struct DeathMessages final : Reflectable
	{
		std::wstring killedByAdmin = L"Death: %victim was killed by an admin";
		SETTING(killedByAdmin, "%victim is replaced with the name of the player.");

		std::wstring killedByPlayer = L"Death: %victim was killed by %killer (%type)";
		SETTING(killedByPlayer, "%victim, %killer and %type, which is for example Gun or Mine, are replaced.");

		std::wstring killedByNpc = L"Death: %victim was killed by an NPC";
		SETTING(killedByNpc, "%victim and %type are replaced.");

		std::wstring killedByOwnWeapon = L"Death: %victim killed himself (%type)";
		SETTING(killedByOwnWeapon, "%victim and %type are replaced.");

		std::wstring suicide = L"Death: %victim committed suicide";
		SETTING(suicide, "For players who destroy their own ship on purpose. %victim is replaced.");

		std::wstring other = L"Death: %victim has died";
		SETTING(other, "For everything else, such as flying into a sun. %victim is replaced.");
	};

	/** @brief Who reads what players write if they don't choose somebody. */
	enum class ChatRange
	{
		System,
		Local,
		Universe,
	};

	/** @brief What the players see in the chat. */
	struct Message final : Reflectable
	{
		ChatRange defaultChat = ChatRange::Universe;
		SETTING(defaultChat,
		    "Who reads what players write: everyone in their system, only ships nearby (Local), or everyone on the server (Universe). Universe is good for a "
		    "server with few players, who otherwise don't notice each other. /s, /l and /u always choose one of them.",
		    Title("Normal chat goes to"));

		bool echoCommands = true;
		SETTING(echoCommands, "Players see the commands that they have typed.");

		bool suppressInvalidCommands = true;
		SETTING(suppressInvalidCommands, "Commands that don't exist are not shown to the other players.", Title("Hide unknown commands"));

		bool helpMessage = true;
		SETTING(helpMessage, "Tells players who log in that /help lists the commands. You don't need this if your greeting already says it.",
		    Title("Message about /help"));

		bool dieMsg = true;
		SETTING(dieMsg, "Shows a message when a player dies.", Title("Death messages"));

		bool dockingMessages = true;
		SETTING(dockingMessages, "Tells players within 15K that someone is docking.");

		std::wstring kickMessage = L"You will be kicked. Reason: %reason";
		SETTING(kickMessage, "What players see before they are kicked. %reason is replaced.");

		uint kickDelay = 5000;
		SETTING(kickDelay, "How long they see it, in milliseconds.");

		MessageStyles styles;
		SETTING(styles, "What messages look like.");

		DeathMessages deaths;
		SETTING(deaths, "What messages about deaths say. An empty text switches the message off.", Title("Death message texts"));
	};

	/** @brief The admin socket, and who can use it. */
	struct Socket final : Reflectable
	{
		bool activated = false;
		SETTING(activated, "Lets other programs control the server through the ports below.");

		std::string bindAddress = "127.0.0.1";
		SETTING(bindAddress,
		    "With 0.0.0.0, programs on other computers can connect too. With 127.0.0.1, only those on this computer can. The address of one of the networks of "
		    "this computer allows only that network.",
		    Title("Address"));

		int port = 1919;
		SETTING(port, "The port for programs that send text in ASCII. 0 switches a port off.", Title("Port for text"));

		int wPort = 1920;
		SETTING(wPort, "The port for programs that send text in Unicode.", Title("Port for Unicode text"));

		int ePort = 1921;
		SETTING(ePort, "The port for programs that send encrypted text in ASCII.", Title("Port for encrypted text"));

		int eWPort = 1922;
		SETTING(eWPort, "The port for programs that send encrypted text in Unicode.", Title("Port for encrypted Unicode text"));

		std::string encryptionKey = "SomeRandomKey000";
		SETTING(encryptionKey, "The key for the encrypted ports. Change it if you use them, because everybody knows this one.");

		std::shared_ptr<BLOWFISH_CTX> blowfish;
		std::map<std::wstring, std::string> passRightsMap = {{L"SuperSecret", "superadmin"}};
		SETTING(passRightsMap,
		    "The passwords for this, and what each allows. These are the same rights as with .setadmin, for example superadmin. The ports stay closed until "
		    "you have replaced the password SuperSecret.",
		    Title("Passwords"), Columns("Password", "Rights"));
	};

	/** @brief Who can't connect to the server. */
	struct Bans final : Reflectable
	{
		bool banAccountOnMatch = false;
		SETTING(
		    banAccountOnMatch, "Bans the account too if the IP address is in the list below, and doesn't only kick the player.", Title("Also ban the account"));

		std::vector<std::wstring> banWildcardsAndIPs;
		SETTING(banWildcardsAndIPs, "Players with one of these IP addresses are kicked. * stands for anything, for example 10.0.*.", Title("Banned IPs"));
	};

	/** @brief A time of the day. */
	struct TimeOfDay final : Reflectable
	{
		uint hour = 3;
		SETTING(hour, "From 0 to 23.", Max(23));

		uint minute = 0;
		SETTING(minute, "From 0 to 59.", Max(59));
	};

	/** @brief What players are told some time before a restart. */
	struct RestartWarning final : Reflectable
	{
		float minutes;
		SETTING(minutes, "How long before the restart. For example, 0.5 is half a minute.", Title("Minutes before"), Min(0));

		std::wstring message;
		SETTING(message, "What the players read. %time is replaced with the time that is left, for example 5 minutes.");

		/**
		 * @brief Creates a warning.
		 * @param minutes How long before the restart.
		 * @param message The text. %time stands for the time that is left.
		 */
		explicit RestartWarning(float minutes = 1, std::wstring message = L"The server restarts in %time.") : minutes(minutes), message(std::move(message)) {}
	};

	/** @brief When the server restarts by itself. */
	struct Restarts final : Reflectable
	{
		std::vector<TimeOfDay> times = {TimeOfDay()};
		SETTING(times,
		    "When the server restarts each day, by the clock of the computer. FLHook only closes the server, and FLWatcher starts it again. Without FLWatcher, "
		    "there are no daily restarts.",
		    Title("Daily restarts"));

		std::vector<RestartWarning> warnings = {RestartWarning(10), RestartWarning(5), RestartWarning(1, L"The server restarts in %time. Please log off NOW!")};
		SETTING(warnings, "What players are told before a restart, and when. Add as many warnings as you like.");

		uint maximumMemory = 1200;
		SETTING(maximumMemory,
		    "The server restarts if it uses more memory than this for a minute, in MB. 0 means no limit. Players are warned a minute before. FLServer crashes "
		    "at about 2000 MB.");

		uint maximumLoad = 3000;
		SETTING(maximumLoad, "The server restarts if its load is higher than this for a minute, in milliseconds. 0 means no limit.");
	};

	/** @brief How players are called on the radio. */
	struct Callsign final : Reflectable
	{
		std::vector<int> allowedFormations = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29};
		SETTING(allowedFormations, "The names of formations that players can get.", Pick(GameList::Formations));

		bool disableRandomisedFormations = false;
		SETTING(disableRandomisedFormations, "NPCs call every player Alpha 1-1.", Title("Always Alpha 1-1"));

		bool disableUsingAffiliationForCallsign = false;
		SETTING(disableUsingAffiliationForCallsign, "NPCs call all players Freelancer instead of using the name of their faction.", Title("Always Freelancer"));
	};

	General general;
	SETTING(general, "Settings of FLHook itself.");

	Plugins plugins;
	SETTING(plugins, "Which plugins are loaded when the server starts.");

	Socket socket;
	SETTING(socket, "For programs that control the server from outside.");

	Message messages;
	SETTING(messages, "Chat and messages.");

	Bans bans;
	SETTING(bans, "Who can't join the server.");

	NpcDistances npcs;
	SETTING(npcs, "Distances in metres. Larger ones look better, but the server has more to do. 0 leaves a distance as it is in the game.", Title("NPCs"));

	GameFixes fixes;
	SETTING(fixes, "Mistakes of the game that FLHook corrects. It also prevents known crashes, which can't be switched off.", Title("Game fixes"));

	Callsign callsign;
	SETTING(callsign, "What NPCs call the players on the radio.");

	Restarts restarts;
	SETTING(restarts, "When the server restarts by itself.");
};
