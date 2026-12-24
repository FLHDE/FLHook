#pragma once

#include <FLHook/FLCore.hpp>

#include <functional>
#include <map>
#include <string>

/** @brief A system. */
struct SystemInfo
{
	std::string sysNick;
	uint systemId = 0;
	float scale = 0;
};

/** @brief Turns a position in the game into a position in a zone. */
struct TransformMatrix
{
	float d[4][4];
};

/** @brief A zone in a system. */
struct Zone
{
	std::string sysNick;
	std::string zoneNick;
	uint systemId = 0;
	TransformMatrix transform {};
	Vector size {};
	Vector pos {};
	int damage = 0;         // per second
	bool encounter = false; // NPCs can appear in it
};

/** @brief A jump gate or a jump hole. */
class JumpPoint
{
  public:
	std::string sysNick;
	std::string jumpNick;
	std::string jumpDestSysNick;
	uint System = 0;
	uint jumpId = 0;
	uint jumpDestSysId = 0;
};

/** @brief A zone with asteroids that can be mined. */
struct LootableZone
{
	std::string zoneNick;
	uint systemId = 0;
	std::string lootNick; // what the asteroids drop
	uint iLootId = 0;
	uint iCrateId = 0;
	uint iMinLoot = 0;
	uint iMaxLoot = 0;
	uint iLootDifficulty = 0;
	Vector size {};
	Vector pos {};
};

namespace Hk::ZoneUtilities
{
	/**
	 * @brief Reads the systems of the game with their zones and jump points. Has to be called before the other functions here.
	 * @param zones Receives the zones with something to mine. Can be null.
	 */
	DLL void ReadUniverse(std::multimap<uint, LootableZone, std::less<>>* zones);

	/**
	 * @brief Reads the zones with something to mine from the file of an asteroid field.
	 * @param zones The zones are added to these.
	 * @param systemNick The nickname of the system.
	 * @param defaultZoneNick The nickname of the zone that the file belongs to.
	 * @param file The file, which is usually in data/solar/asteroids.
	 */
	DLL void ReadLootableZone(
	    std::multimap<uint, LootableZone, std::less<>>& zones, const std::string& systemNick, const std::string& defaultZoneNick, const std::string& file);

	/**
	 * @brief Reads all zones of a system with something to mine.
	 * @param zones The zones are added to these.
	 * @param systemNick The nickname of the system.
	 * @param file The file of the system.
	 */
	DLL void ReadSystemLootableZones(std::multimap<uint, LootableZone, std::less<>>& zones, const std::string& systemNick, const std::string& file);

	/**
	 * @brief Reads the zones and jump points of a system.
	 * @param zones The zones with something to mine, which get their position and size.
	 * @param systemNick The nickname of the system.
	 * @param file The file of the system.
	 */
	DLL void ReadSystemZones(std::multimap<uint, LootableZone, std::less<>>& zones, const std::string& systemNick, const std::string& file);

	/**
	 * @brief Checks whether a position is in a zone.
	 * @param systemId The system.
	 * @param pos The position.
	 * @param rlz Receives the zone.
	 * @return True if that is the case.
	 */
	DLL bool InZone(uint systemId, const Vector& pos, Zone& rlz);

	/**
	 * @brief Checks whether a position is in a zone that damages ships.
	 * @param systemId The system.
	 * @param pos The position.
	 * @param rlz Receives the zone.
	 * @return True if that is the case.
	 */
	DLL bool InDeathZone(uint systemId, const Vector& pos, Zone& rlz);

	/**
	 * @brief Finds what is known about a system.
	 * @param systemId The system.
	 * @return The system, or null if there is no such system.
	 */
	DLL SystemInfo* GetSystemInfo(uint systemId);

	/** @brief Shows all zones with something to mine in the console. */
	DLL void PrintZones();
} // namespace Hk::ZoneUtilities
