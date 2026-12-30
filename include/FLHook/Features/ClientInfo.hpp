#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/FLCore.hpp>

#include <array>
#include <list>
#include <string>

/** @brief Whose death messages a player wants to see. */
enum class ShownDeathMessages
{
	All = 0,
	System = 1,
	None = 2,
	Self = 3,
};

/** @brief How large the chat is. */
enum class ChatSize
{
	Default = 0,
	Small = 1,
	Big = 2,
};

/** @brief The font of the chat. */
enum class ChatStyle
{
	Default = 0,
	Bold = 1,
	Italic = 2,
	Underline = 3,
};

/** @brief Credits that a character gets the next time it is selected. */
struct MoneyFix
{
	std::wstring character;
	uint amount;

	/**
	 * @brief Checks whether both are about the same character.
	 * @param other The other one.
	 * @return True if that is the case.
	 */
	bool operator==(const MoneyFix& other) const { return character.compare(other.character) == 0; };
};

/** @brief Somebody whose messages a player does not want to see. */
struct IgnoreInfo
{
	std::wstring character;
	std::wstring flags;
};

/** @brief What FLHook keeps about a player. */
struct ClientData
{
	uint ship = 0;         // 0 if they are not in space
	mstime spawnTime = 0;  // when they have left the base
	DamageList lastDamage; // who has damaged them last, for the death message

	std::list<MoneyFix> moneyFixes;
	uint tradePartner = 0;
	uint boughtShip = 0; // the type of the ship they have just bought, until its equipment arrives
	mstime saveTime = 0; // when the character is saved because its cargo has changed, or 0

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
	bool isRespawning = false;       // from the destruction of their ship until they have the same character back
	mstime f1Time = 0;               // when somebody who has pressed F1 gets there, or 0
	mstime f1DisconnectTime = 0;     // when the ship of somebody who has left disappears, or 0

	std::list<IgnoreInfo> ignoreList;

	ShownDeathMessages deathMessages = ShownDeathMessages::All;
	ChatSize deathMessageSize = ChatSize::Default;
	ChatSize chatSize = ChatSize::Default;
	ChatStyle chatStyle = ChatStyle::Default;
	bool readsUniverseChat = true;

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
extern DLL std::array<ClientData, MAX_CLIENT_ID + 1> ClientInfo;
