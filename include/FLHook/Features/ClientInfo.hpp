#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/FLCore.hpp>

#include <array>
#include <list>
#include <string>

/** @brief Whose death messages a player wants to see. */
enum DIEMSGTYPE
{
	DIEMSG_ALL = 0,
	DIEMSG_SYSTEM = 1,
	DIEMSG_NONE = 2,
	DIEMSG_SELF = 3,
};

/** @brief How large the chat is. */
enum CHATSIZE
{
	CS_DEFAULT = 0,
	CS_SMALL = 1,
	CS_BIG = 2,
};

/** @brief The font of the chat. */
enum CHATSTYLE
{
	CST_DEFAULT = 0,
	CST_BOLD = 1,
	CST_ITALIC = 2,
	CST_UNDERLINE = 3,
};

/** @brief Credits that a character gets the next time it is selected. */
struct MONEY_FIX
{
	std::wstring character;
	uint amount;

	/**
	 * @brief Checks whether both are about the same character.
	 * @param other The other one.
	 * @return True if that is the case.
	 */
	bool operator==(const MONEY_FIX& other) const { return character.compare(other.character) == 0; };
};

/** @brief Somebody whose messages a player does not want to see. */
struct IGNORE_INFO
{
	std::wstring character;
	std::wstring flags;
};

/** @brief What FLHook keeps about a player. */
struct CLIENT_INFO
{
	uint ship = 0;         // 0 on a base
	mstime spawnTime = 0;  // when they have left the base
	DamageList lastDamage; // who has damaged them last, for the death message

	std::list<MONEY_FIX> moneyFixes;
	uint tradePartner = 0;

	bool isCruiseActive = false;
	bool isThrusterActive = false;
	bool isEngineKilled = false;
	bool isInTradelane = false;

	uint baseEnterTime = 0; // these two are for kicking players who do nothing
	uint characterMenuEnterTime = 0;
	mstime kickTime = 0; // when they get kicked, or 0

	uint lastExitedBaseId = 0;
	bool isDisconnected = false;

	bool wasInCharacterMenu = false; // whether they have been in the character menu
	mstime f1Time = 0;               // when somebody who has pressed F1 gets there, or 0
	mstime f1DisconnectTime = 0;     // when the ship of somebody who has left disappears, or 0

	std::list<IGNORE_INFO> ignoreList;

	DIEMSGTYPE deathMessages = DIEMSG_ALL;
	CHATSIZE deathMessageSize = CS_DEFAULT;
	CHATSIZE chatSize = CS_DEFAULT;
	CHATSTYLE chatStyle = CST_DEFAULT;

	uint connects = 0; // goes up with each player who gets this ID
	uint groupId = 0;  // their group before they went to the character menu

	std::wstring hostName;

	bool isSpawnProtected = false; // right after they have left a base

	// What others call the player on the radio, for example Lambda 1-6
	uint formationNumber1 = 0;
	uint formationNumber2 = 0;
	uint formationTag = 0;
};

// What FLHook keeps about each player
extern DLL std::array<CLIENT_INFO, MAX_CLIENT_ID + 1> ClientInfo;
