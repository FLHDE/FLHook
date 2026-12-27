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
		uint antiDockKill = 4000;
		uint antiF1 = 0;
		bool changeCruiseDisruptorBehaviour = false;
		bool debugMode = false;
		bool disableCharfileEncryption = false;
		uint disconnectDelay = 0;
		uint disableNPCSpawns = 0;
		bool localTime = false;
		uint maxGroupSize = 8;
		bool persistGroup = false;
		uint reservedSlots = 0;
		float torpMissileBaseDamageMultiplier = 1.0f;
		bool logPerformanceTimers = false;

		std::vector<std::wstring> disabledCommands;
		bool tempBansEnabled = true;
		std::vector<std::wstring> chatSuppressList;
		std::vector<std::string> noPVPSystems;

		std::vector<uint> noPVPSystemsHashed;
		uint antiBaseIdle = 600;
		uint antiCharMenuIdle = 600;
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

	/** @brief Which plugins are loaded when the server starts. */
	struct Plugins final : Reflectable
	{
		bool loadAllPlugins = false;
		// A good start for any server, see docs/installation.md. All others are in the release too, but only do something once an admin wants them.
		std::vector<std::string> plugins = {"anti_jump_disconnect", "autobuy", "chat", "connection_monitor", "crash_catcher", "misc_commands"};
	};

	/** @brief What the messages of FLHook look like. */
	struct MessageStyles final : Reflectable
	{
		TextStyle echo = {static_cast<MessageColor>(0x00AA00), MessageFormat::Small};
		TextStyle userCommands = {MessageColor::Lime, MessageFormat::Small};
		TextStyle adminCommands = {MessageColor::Lime, MessageFormat::Small};
		TextStyle deaths = {static_cast<MessageColor>(0x8C1919), MessageFormat::Bold};
		TextStyle deathsInSystem = {static_cast<MessageColor>(0xBD1919), MessageFormat::Bold};
		TextStyle kick = {MessageColor::Red, MessageFormat::BigAndWide};
	};

	/** @brief What the players are told when somebody dies. */
	struct DeathMessages final : Reflectable
	{
		std::wstring killedByAdmin = L"Death: %victim was killed by an admin";
		std::wstring killedByPlayer = L"Death: %victim was killed by %killer (%type)";
		std::wstring killedByNpc = L"Death: %victim was killed by an NPC";
		std::wstring killedByOwnWeapon = L"Death: %victim killed himself (%type)";
		std::wstring suicide = L"Death: %victim committed suicide";
		std::wstring other = L"Death: %victim has died";
	};

	/** @brief What the players see in the chat. */
	struct Message final : Reflectable
	{
		bool defaultLocalChat = false;
		bool echoCommands = true;
		bool suppressInvalidCommands = true;
		bool dieMsg = true;
		bool dockingMessages = true;
		std::wstring kickMessage = L"You will be kicked. Reason: %reason";
		uint kickDelay = 5000;
		MessageStyles styles;
		DeathMessages deaths;
	};

	/** @brief The admin socket, and who can use it. */
	struct Socket final : Reflectable
	{
		bool activated = false;
		std::string bindAddress = "0.0.0.0";
		int port = 1919;
		int wPort = 1920;
		int ePort = 1921;
		int eWPort = 1922;
		std::string encryptionKey = "SomeRandomKey000";

		std::shared_ptr<BLOWFISH_CTX> bfCTX;
		std::map<std::wstring, std::string> passRightsMap = {{L"SuperSecret", "superadmin"}};
	};

	/** @brief Who can't connect to the server. */
	struct Bans final : Reflectable
	{
		bool banAccountOnMatch = false;
		std::vector<std::wstring> banWildcardsAndIPs;
	};

	/** @brief A time of the day. */
	struct TimeOfDay final : Reflectable
	{
		uint hour = 4;
		uint minute = 0;
	};

	/** @brief What players are told some time before a restart. */
	struct RestartWarning final : Reflectable
	{
		float minutes;
		std::wstring message;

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
		std::vector<TimeOfDay> times;
		std::vector<RestartWarning> warnings = {RestartWarning(10), RestartWarning(5), RestartWarning(1)};
		uint maximumMemory = 1200;
		uint maximumLoad = 3000;
	};

	/** @brief How players are called on the radio. */
	struct Callsign final : Reflectable
	{
		std::vector<int> allowedFormations = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29};
		bool disableRandomisedFormations = false;
		bool disableUsingAffiliationForCallsign = false;
	};

	General general;
	Plugins plugins;
	Socket socket;
	Bans bans;
	Message messages;
	Callsign callsign;
	Restarts restarts;
};
