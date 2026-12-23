#pragma once

#include "plugin.h"

struct HookEntry
{
	FARPROC fpProc;
	long dwRemoteAddress;
	FARPROC fpOldProc;
};

struct CARGO_INFO
{
	uint iId;
	int iCount;
	uint iArchId;
	float fStatus;
	bool bMission;
	bool bMounted;
	CacheString hardpoint;
};

// money stuff
struct MONEY_FIX
{
	std::wstring character;
	uint uAmount;

	bool operator==(const MONEY_FIX& mf1) const { return character.compare(mf1.character) == 0; };
};

// ignore
struct IGNORE_INFO
{
	std::wstring character;
	std::wstring wscFlags;
};

// resolver
struct RESOLVE_IP
{
	ClientId client;
	uint iConnects;
	std::wstring wscIP;
	std::wstring wscHostname;
};

struct CLIENT_INFO
{
	// kill msgs
	uint ship = 0;
	uint shipOld = 0;
	mstime tmSpawnTime = 0;

	DamageList dmgLast;

	// money cmd
	std::list<MONEY_FIX> lstMoneyFix;

	// anticheat
	uint iTradePartner = 0;

	// change cruise disruptor behaviour
	bool bCruiseActivated = false;
	bool bThrusterActivated = false;
	bool bEngineKilled = false;
	bool bTradelane = false;

	// idle kicks
	uint iBaseEnterTime = 0;
	uint iCharMenuEnterTime = 0;

	// msg, wait and kick
	mstime tmKickTime = 0;

	// eventmode
	uint iLastExitedBaseId = 0;
	bool bDisconnected = false;

	// f1 laming
	bool bCharSelected = false;
	mstime tmF1Time = 0;
	mstime tmF1TimeDisconnect = 0;

	// ignore usercommand
	std::list<IGNORE_INFO> lstIgnore;

	// user settings
	DIEMSGTYPE dieMsg = DIEMSG_ALL;
	CHATSIZE dieMsgSize = CS_DEFAULT;
	CHATSIZE chatSize = CS_DEFAULT;
	CHATSTYLE chatStyle = CST_DEFAULT;

	// bans
	uint iConnects = 0; // incremented when player connects

	// Group
	uint iGroupId = 0;

	// other
	std::wstring wscHostname;

	bool bSpawnProtected = false;
	bool bUseServersideHitDetection = false; // used by AC Plugin

	// Your randomly assigned formation tag, e.g. Navy Lambda 1-6
	uint formationNumber1 = 0;
	uint formationNumber2 = 0;
	uint formationTag = 0;
};

// taken from directplay
typedef struct _DPN_CONNECTION_INFO
{
	DWORD dwSize;
	DWORD dwRoundTripLatencyMS;
	DWORD dwThroughputBPS;
	DWORD dwPeakThroughputBPS;
	DWORD dwBytesSentGuaranteed;
	DWORD dwPacketsSentGuaranteed;
	DWORD dwBytesSentNonGuaranteed;
	DWORD dwPacketsSentNonGuaranteed;
	DWORD dwBytesRetried;
	DWORD dwPacketsRetried;
	DWORD dwBytesDropped;
	DWORD dwPacketsDropped;
	DWORD dwMessagesTransmittedHighPriority;
	DWORD dwMessagesTimedOutHighPriority;
	DWORD dwMessagesTransmittedNormalPriority;
	DWORD dwMessagesTimedOutNormalPriority;
	DWORD dwMessagesTransmittedLowPriority;
	DWORD dwMessagesTimedOutLowPriority;
	DWORD dwBytesReceivedGuaranteed;
	DWORD dwPacketsReceivedGuaranteed;
	DWORD dwBytesReceivedNonGuaranteed;
	DWORD dwPacketsReceivedNonGuaranteed;
	DWORD dwMessagesReceived;
} DPN_CONNECTION_INFO, *PDPN_CONNECTION_INFO;

struct PlayerInfo
{
	uint client = 0;
	std::wstring character;
	std::wstring wscBase;
	std::wstring wscSystem;
	uint iSystem = 0;
	uint ship = 0;
	DPN_CONNECTION_INFO connectionInfo {};
	std::wstring wscIP;
	std::wstring wscHostname;
};

struct BaseHealth
{
	float currentHealth;
	float maxHealth;
};

struct PatchInfoEntry
{
	ulong pAddress;
	void* pNewValue;
	uint iSize;
	void* pOldValue;
	bool bAlloced;
};

struct PatchInfo
{
	const char* szBinName;
	ulong pBaseAddress;

	PatchInfoEntry piEntries[128];
};

struct DataMarketItem
{
	uint iArchId;
	float fRep;
};

struct BaseInfo
{
	uint baseId = 0;
	std::string scBasename;
	uint iObjectId = 0;
	bool bDestroyed = false;
	std::list<DataMarketItem> lstMarketMisc;
};

struct GroupMember
{
	ClientId client;
	std::wstring character;
};

struct SpecialChatIds
{
	enum : uint
	{
		CONSOLE = 0,

		PLAYER_MIN = 1,
		PLAYER_MAX = 249,

		SPECIAL_BASE = 0x10000,
		UNIVERSE = SPECIAL_BASE | 0,
		SYSTEM = SPECIAL_BASE | 1,
		LOCAL = SPECIAL_BASE | 2,
		GROUP = SPECIAL_BASE | 3,
		GROUP_EVENT = SPECIAL_BASE | 4
	};
};

struct SystemInfo
{
	/** The system nickname */
	std::string sysNick;

	/** The system id */
	uint systemId = 0;

	/** The system scale */
	float scale = 0;
};

struct TransformMatrix
{
	float d[4][4];
};

struct Zone
{
	/** The system nickname */
	std::string sysNick;

	/** The zone nickname */
	std::string zoneNick;

	/** The id of the system for this zone */
	uint systemId = 0;

	/** The zone transformation matrix */
	TransformMatrix transform {};

	/** The zone ellipsoid size */
	Vector size {};

	/** The zone position */
	Vector pos {};

	/** The damage this zone causes per second */
	int damage = 0;

	/** Is this an encounter zone */
	bool encounter = false;
};

class JumpPoint
{
  public:
	/** The system nickname */
	std::string sysNick;

	/** The jump point nickname */
	std::string jumpNick;

	/** The jump point destination system nickname */
	std::string jumpDestSysNick;

	/** The id of the system for this jump point. */
	uint System = 0;

	/** The id of the jump point. */
	uint jumpId = 0;

	/** The jump point destination system id */
	uint jumpDestSysId = 0;
};

struct LootableZone
{
	/** The zone nickname */
	std::string zoneNick;

	/** The id of the system for this lootable zone */
	uint systemId = 0;

	/** The nickname and arch id of the loot dropped by the asteroids */
	std::string lootNick;
	uint iLootId = 0;

	/** The arch id of the crate the loot is dropped in */
	uint iCrateId = 0;

	/** The minimum number of loot items to drop */
	uint iMinLoot = 0;

	/** The maximum number of loot items to drop */
	uint iMaxLoot = 0;

	/** The drop difficultly */
	uint iLootDifficulty = 0;

	/** The lootable zone ellipsoid size */
	Vector size {};

	/** The lootable zone position */
	Vector pos {};
};

struct Light
{
	std::string nickname;
	uint archId = 0;
	float bulbSize = 0;
	float glowSize = 0;
	float intensity = 0;
	Vector glowColor {};
	Vector color {};
	Vector minColor {};
	bool dockingLight = false;
	bool alwaysOn = false;
	float flareConeMin = 0;
	float flareConeMax = 0;
	int lightSourceCone = 0;

	bool blinks = false;
	float delay = 0;
	float blinkDuration = 0;
};
