#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/FLCore.hpp>

#include <array>
#include <list>
#include <string>

enum DIEMSGTYPE
{
	DIEMSG_ALL = 0,
	DIEMSG_SYSTEM = 1,
	DIEMSG_NONE = 2,
	DIEMSG_SELF = 3,
};

enum CHATSIZE
{
	CS_DEFAULT = 0,
	CS_SMALL = 1,
	CS_BIG = 2,
};

enum CHATSTYLE
{
	CST_DEFAULT = 0,
	CST_BOLD = 1,
	CST_ITALIC = 2,
	CST_UNDERLINE = 3,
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

//! What FLHook keeps about each player
extern DLL std::array<CLIENT_INFO, MaxClientId + 1> ClientInfo;
