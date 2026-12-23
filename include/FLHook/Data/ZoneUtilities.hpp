#pragma once

#include <FLHook/FLCore.hpp>

#include <functional>
#include <map>
#include <string>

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

namespace Hk::ZoneUtilities
{
	DLL void ReadUniverse(std::multimap<uint, LootableZone, std::less<>>* zones);
	DLL void ReadLootableZone(
	    std::multimap<uint, LootableZone, std::less<>>& zones, const std::string& systemNick, const std::string& defaultZoneNick, const std::string& file);
	DLL void ReadSystemLootableZones(std::multimap<uint, LootableZone, std::less<>>& zones, const std::string& systemNick, const std::string& file);
	DLL void ReadSystemZones(std::multimap<uint, LootableZone, std::less<>>& zones, const std::string& systemNick, const std::string& file);
	DLL bool InZone(uint systemId, const Vector& pos, Zone& rlz);
	DLL bool InDeathZone(uint systemId, const Vector& pos, Zone& rlz);
	DLL SystemInfo* GetSystemInfo(uint systemId);
	DLL void PrintZones();
} // namespace Hk::ZoneUtilities
