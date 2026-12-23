#pragma once

// A base class/struct used for denoting that a class can be scanned.
// Reflectable values are numbers, bool, enums, std::string, std::wstring, Reflectable, and std::vector and std::map of these.
// Reflectables are interepreted as headers of the provided name.
// Circular references are not handled and will crash.
// Marking a field as reflectable without properly initalizing it will crash upon attempted deserialization.
// Ensure that the default CTOR initalizes all fields.
struct DLL Reflectable
{
	virtual ~Reflectable() = default;
	virtual std::string File() { return {}; }
};

#include <Tools/Serialization/Serializer.hpp>

struct DLL FLHookConfig final : Reflectable, Singleton<FLHookConfig>
{
	std::string File() override;

	struct General final : Reflectable
	{
		//! Time of invulnerability upon undock in miliseconds.
		//! Protected player can also not inflict any damage.
		uint antiDockKill = 4000;
		//! Number of miliseconds the player character remains in space after disconnecting.
		uint antiF1 = 0;
		//! Disable the cruise disrupting effects.
		bool changeCruiseDisruptorBehaviour = false;
		//! If true, enables FLHook debug mode.
		bool debugMode = false;

		//! If true, it encodes player characters to bini (binary ini)
		bool disableCharfileEncryption = false;
		//! If a player disconnects in space, their ship will remain in game world for the time specified, in miliseconds.
		uint disconnectDelay = 0;
		//! If above zero, disables NPC spawns if "server load in ms" goes above the specified value.
		uint disableNPCSpawns = 0;

		//! If true, it uses local time when rendering current time instead of server time,
		//! in for example, "/time" function.
		bool localTime = false;
		//! Maximum amount of players in a group.
		uint maxGroupSize = 8;
		//! If true, players stay in their group when they switch to another character.
		bool persistGroup = false;
		//! Number of slots reserved to specified accounts.
		uint reservedSlots = 0;
		//! Global damage multiplier to missile and torpedo type weapons.
		float torpMissileBaseDamageMultiplier = 1.0f;
		//! If true, it logs performance of functions if they take too long to execute.
		bool logPerformanceTimers = false;

		bool tempBansEnabled = true;

		//! A vector of forbidden words/phrases, which will not be processed and sent to other players
		std::vector<std::wstring> chatSuppressList;
		//! Vector of systems where players can't deal damage to one another.
		std::vector<std::string> noPVPSystems;

		std::vector<uint> noPVPSystemsHashed;

		//! Amount of time spent idly on a base resulting in a server kick, in seconds.
		uint antiBaseIdle = 600;
		//! Amount of time spent idly on character select screen resulting in a server kick, in seconds.
		uint antiCharMenuIdle = 600;
		//! Bases that beam commands will not work for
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
		std::vector<uint> noBeamBasesHashed;
	};

	struct Plugins final : Reflectable
	{
		//! If true, loads all plugins on FLHook startup.
		bool loadAllPlugins = true;
		//! Contains a list of plugins to be enabled on startup if loadAllPlugins is false,
		//! or plugins to be excluded from being loaded on startup if loadAllPlugins is true.
		std::vector<std::string> plugins;
	};

	struct MsgStyle final : Reflectable
	{
		std::wstring msgEchoStyle = L"0x00AA0090";
		std::wstring deathMsgStyle = L"0x19198C01";
		std::wstring deathMsgStyleSys = L"0x1919BD01";
		//! Time in ms between kick message rendering and actual server kick occuring.
		uint kickMsgPeriod = 5000;
		//! Kick message content.
		std::wstring kickMsg = LR"(<TRA data=" 0x0000FF10 " mask=" - 1 "/><TEXT>You will be kicked. Reason: %reason</TEXT>)";
		std::wstring userCmdStyle = L"0x00FF0090";
		std::wstring adminCmdStyle = L"0x00FF0090";
		//! Death message for admin kills.
		std::wstring deathMsgTextAdminKill = L"Death: %victim was killed by an admin";
		//! Default player to player kill message.
		std::wstring deathMsgTextPlayerKill = L"Death: %victim was killed by %killer (%type)";
		//! Death message for weapon self-kills.
		std::wstring deathMsgTextSelfKill = L"Death: %victim killed himself (%type)";
		//! Death message for player deaths to NPCs.
		std::wstring deathMsgTextNPC = L"Death: %victim was killed by an NPC";
		//! Death message for environmental deaths.
		std::wstring deathMsgTextSuicide = L"Death: %victim committed suicide";
	};

	struct Message final : Reflectable
	{
		MsgStyle msgStyle;

		//! If true, messages will sent only to local ships
		bool defaultLocalChat = false;

		//! If true, sends a copy of submitted commands to the player's chatlog.
		bool echoCommands = true;

		//! If true, invalid commands are not echo'ed
		bool suppressInvalidCommands = true;

		//! If true, player's death renders the default message.
		bool dieMsg = true;

		//! Broadcasts a message that the player is attempting docking to all players in range
		//! currently hardcoded to 15K
		bool dockingMessages = true;
	};

	struct Socket final : Reflectable
	{
		bool activated = false;
		int port = 1919;
		int wPort = 1920;
		int ePort = 1921;
		int eWPort = 1922;
		std::string encryptionKey = "SomeRandomKey000";

		std::shared_ptr<BLOWFISH_CTX> bfCTX;
		std::map<std::wstring, std::string> passRightsMap = {{L"SuperSecret", "superadmin"}};
	};

	struct UserCommands final : Reflectable
	{
		//! Can users use SetDieMsgSize command
		bool userCmdSetDieMsgSize = true;
		//! Can users use SetDieMsg command
		bool userCmdSetDieMsg = true;
		//! Can users use SetChatFont command
		bool userCmdSetChatFont = true;
		//! Can users use Ignore command
		bool userCmdIgnore = true;
		//! Can users use Help command
		bool userCmdHelp = true;
		//! Maximum size of users added via /ignore command 
		uint userCmdMaxIgnoreList = 0;
	};

	struct Bans final : Reflectable
	{
		//! If true, apply a vanilla FLServer ban in case of a wildcard/IP match on top of kicking them.
		bool banAccountOnMatch = false;
		//! Instantly kicks any player with a matching IP or matching IP range.
		std::vector<std::wstring> banWildcardsAndIPs;
	};

	struct Callsign final : Reflectable
	{
		//! The mapping of numbers to formations. 1, min = Alpha. 29, max = Yanagi
		std::vector<int> allowedFormations = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29};
		
		//! If true, formations and numbers will not be assigned to ships. All ships will be alpha 1-1.
		bool disableRandomisedFormations = false;

		//! If true, NPCs will refer to all players as freelancer
		bool disableUsingAffiliationForCallsign = false;
	};

	General general;
	Plugins plugins;
	Socket socket;
	UserCommands userCommands;
	Bans bans;
	Message messages;
	Callsign callsign;
};
