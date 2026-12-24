#include "Global.hpp"

/** @brief Reads the zones and jump points of all systems from the files of the game, so that plugins can find out where something is. */
namespace Hk::ZoneUtilities
{
	using LootableZones = std::multimap<uint, LootableZone, std::less<>>;

	// All of these by the ID of the system
	static std::map<uint, SystemInfo> mapSystems;

	static std::multimap<uint, Zone> allZones;

	static std::multimap<uint, JumpPoint> JumpPoints;

	// A zone that causes more damage per second than this kills everybody who stays in it
	constexpr int DEATH_ZONE_DAMAGE = 250;

	/**
	 * @brief Multiplies two matrices.
	 * @param mat1 The first matrix.
	 * @param mat2 The second matrix.
	 * @return The result.
	 */
	static TransformMatrix MultiplyMatrix(const TransformMatrix& mat1, const TransformMatrix& mat2)
	{
		TransformMatrix result = {0};
		for (int i = 0; i < 4; i++)
			for (int j = 0; j < 4; j++)
				for (int k = 0; k < 4; k++)
					result.d[i][j] += mat1.d[i][k] * mat2.d[k][j];
		return result;
	}

	/**
	 * @brief Prepares the check whether something is inside a zone.
	 * @param position The center of the zone.
	 * @param rotation The rotation of the zone in degrees.
	 * @return The matrix that converts a position in the system to one relative to the zone.
	 */
	static TransformMatrix SetupTransform(const Vector& position, const Vector& rotation)
	{
		constexpr float RADIANS = std::numbers::pi_v<float> / 180;
		const float sinX = std::sin(rotation.x * RADIANS), cosX = std::cos(rotation.x * RADIANS);
		const float sinY = std::sin(rotation.y * RADIANS), cosY = std::cos(rotation.y * RADIANS);
		const float sinZ = std::sin(rotation.z * RADIANS), cosZ = std::cos(rotation.z * RADIANS);

		const TransformMatrix move = {{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}, {-position.x, -position.y, -position.z, 1}}};
		const TransformMatrix rotateX = {{{1, 0, 0, 0}, {0, cosX, sinX, 0}, {0, -sinX, cosX, 0}, {0, 0, 0, 1}}};
		const TransformMatrix rotateY = {{{cosY, 0, -sinY, 0}, {0, 1, 0, 0}, {sinY, 0, cosY, 0}, {0, 0, 0, 1}}};
		const TransformMatrix rotateZ = {{{cosZ, sinZ, 0, 0}, {-sinZ, cosZ, 0, 0}, {0, 0, 1, 0}, {0, 0, 0, 1}}};
		return MultiplyMatrix(MultiplyMatrix(MultiplyMatrix(move, rotateX), rotateY), rotateZ);
	}

	/**
	 * @brief Calls a function for every section of a file of the game.
	 * @param file The file, in the data folder.
	 * @param read The function.
	 */
	static void ForEachSection(const std::string& file, const std::function<void(INI_Reader&)>& read)
	{
		INI_Reader ini;
		if (!ini.open(("..\\data\\" + file).c_str(), false))
			return;

		while (ini.read_header())
			read(ini);
		ini.close();
	}

	/**
	 * @brief Reads a nickname.
	 * @param ini The open INI file.
	 * @return The nickname in lower case.
	 */
	static std::string GetName(INI_Reader& ini)
	{
		return ToLower(std::string(ini.get_value_string()));
	}

	/**
	 * @brief Reads three numbers.
	 * @param ini The open INI file.
	 * @return The numbers.
	 */
	static Vector GetVector(INI_Reader& ini)
	{
		return {ini.get_value_float(0), ini.get_value_float(1), ini.get_value_float(2)};
	}

	void ReadLootableZone(LootableZones& zones, const std::string& systemNick, const std::string& defaultZoneNick, const std::string& file)
	{
		ForEachSection(file, [&](INI_Reader& ini) {
			if (!ini.is_header("LootableZone"))
				return;

			LootableZone zone;
			zone.systemId = CreateID(systemNick.c_str());
			zone.zoneNick = defaultZoneNick;
			while (ini.read_value())
			{
				if (ini.is_value("zone"))
					zone.zoneNick = GetName(ini);
				else if (ini.is_value("dynamic_loot_container"))
					zone.iCrateId = CreateID(GetName(ini).c_str());
				else if (ini.is_value("dynamic_loot_commodity"))
				{
					zone.lootNick = GetName(ini);
					zone.iLootId = CreateID(zone.lootNick.c_str());
				}
				else if (ini.is_value("dynamic_loot_count"))
				{
					zone.iMinLoot = ini.get_value_int(0);
					zone.iMaxLoot = ini.get_value_int(1);
				}
				else if (ini.is_value("dynamic_loot_difficulty"))
					zone.iLootDifficulty = ini.get_value_int(0);
			}

			const auto isSameZone = [&zone](const auto& entry) {
				return entry.second.zoneNick == zone.zoneNick;
			};
			if (std::ranges::none_of(zones, isSameZone))
				zones.insert({zone.systemId, zone});
		});
	}

	void ReadSystemLootableZones(LootableZones& zones, const std::string& systemNick, const std::string& file)
	{
		ForEachSection("universe\\" + file, [&](INI_Reader& ini) {
			if (!ini.is_header("Asteroids"))
				return;

			std::string zoneNick;
			std::string zoneFile;
			while (ini.read_value())
			{
				if (ini.is_value("zone"))
					zoneNick = GetName(ini);
				else if (ini.is_value("file"))
					zoneFile = ini.get_value_string();
			}
			ReadLootableZone(zones, systemNick, zoneNick, zoneFile);
		});
	}

	/**
	 * @brief Reads a zone.
	 * @param ini The open INI file.
	 * @param systemNick The nickname of the system.
	 * @return The zone.
	 */
	static Zone ReadZone(INI_Reader& ini, const std::string& systemNick)
	{
		Zone zone;
		zone.sysNick = systemNick;
		zone.systemId = CreateID(systemNick.c_str());

		Vector rotation {};
		while (ini.read_value())
		{
			if (ini.is_value("nickname"))
				zone.zoneNick = GetName(ini);
			else if (ini.is_value("pos"))
				zone.pos = GetVector(ini);
			else if (ini.is_value("rotate"))
			{
				rotation = GetVector(ini);
				rotation = {180 + rotation.x, 180 + rotation.y, 180 + rotation.z};
			}
			else if (ini.is_value("size"))
			{
				// Spheres only have one value
				zone.size = GetVector(ini);
				if (zone.size.y == 0 || zone.size.z == 0)
					zone.size.y = zone.size.z = zone.size.x;
			}
			else if (ini.is_value("damage"))
				zone.damage = ini.get_value_int(0);
			else if (ini.is_value("encounter"))
				zone.encounter = true;
		}
		zone.transform = SetupTransform(zone.pos, rotation);
		return zone;
	}

	/**
	 * @brief Reads an object of a system.
	 * @param ini The open INI file.
	 * @param systemNick The nickname of the system.
	 * @return The object. Only jump points have a destination.
	 */
	static JumpPoint ReadJumpPoint(INI_Reader& ini, const std::string& systemNick)
	{
		JumpPoint jump;
		jump.sysNick = systemNick;
		jump.System = CreateID(systemNick.c_str());
		while (ini.read_value())
		{
			if (ini.is_value("nickname"))
			{
				jump.jumpNick = GetName(ini);
				jump.jumpId = CreateID(jump.jumpNick.c_str());
			}
			else if (ini.is_value("goto"))
			{
				jump.jumpDestSysNick = ini.get_value_string(0);
				jump.jumpDestSysId = CreateID(jump.jumpDestSysNick.c_str());
			}
		}
		return jump;
	}

	void ReadSystemZones(LootableZones& zones, const std::string& systemNick, const std::string& file)
	{
		ForEachSection("universe\\" + file, [&](INI_Reader& ini) {
			if (ini.is_header("zone"))
			{
				const auto zone = ReadZone(ini, systemNick);
				const auto isSameZone = [&zone](const auto& entry) {
					return entry.second.zoneNick == zone.zoneNick;
				};
				if (const auto lootable = std::ranges::find_if(zones, isSameZone); lootable != zones.end())
				{
					lootable->second.pos = zone.pos;
					lootable->second.size = zone.size;
				}
				allZones.insert({zone.systemId, zone});
			}
			else if (ini.is_header("Object"))
			{
				if (const auto jump = ReadJumpPoint(ini, systemNick); !jump.jumpDestSysNick.empty())
					JumpPoints.insert({jump.System, jump});
			}
		});
	}

	void ReadUniverse(LootableZones* zones)
	{
		mapSystems.clear();
		allZones.clear();
		JumpPoints.clear();

		ForEachSection("universe\\universe.ini", [zones](INI_Reader& ini) {
			if (!ini.is_header("System"))
				return;

			SystemInfo system;
			system.scale = 1.0f;
			std::string file;
			while (ini.read_value())
			{
				if (ini.is_value("nickname"))
					system.sysNick = GetName(ini);
				else if (ini.is_value("file"))
					file = ini.get_value_string();
				else if (ini.is_value("NavMapScale"))
					system.scale = ini.get_value_float(0);
			}
			system.systemId = CreateID(system.sysNick.c_str());
			mapSystems[system.systemId] = system;

			LootableZones unused;
			if (zones)
				ReadSystemLootableZones(*zones, system.sysNick, file);
			ReadSystemZones(zones ? *zones : unused, system.sysNick, file);
		});
	}

	/**
	 * @brief Checks whether a position is in a zone. Zones are ellipsoids.
	 * @param zone The zone.
	 * @param pos The position.
	 * @return True if that is the case.
	 */
	static bool IsInside(const Zone& zone, const Vector& pos)
	{
		const auto& m = zone.transform.d;
		const float x = (pos.x * m[0][0] + pos.y * m[1][0] + pos.z * m[2][0] + m[3][0]) / zone.size.x;
		const float y = (pos.x * m[0][1] + pos.y * m[1][1] + pos.z * m[2][1] + m[3][1]) / zone.size.y;
		const float z = (pos.x * m[0][2] + pos.y * m[1][2] + pos.z * m[2][2] + m[3][2]) / zone.size.z;

		// Zones are ellipsoids
		return x * x + y * y + z * z <= 1;
	}

	/**
	 * @brief Finds the zone at a position.
	 * @param systemId The system.
	 * @param pos The position.
	 * @param rlz Receives the zone.
	 * @param onlyDeathZones Whether only zones count that damage ships.
	 * @return False if there is none.
	 */
	static bool FindZone(uint systemId, const Vector& pos, Zone& rlz, bool onlyDeathZones)
	{
		const auto [start, end] = allZones.equal_range(systemId);
		const auto zone = std::find_if(start, end, [&pos, onlyDeathZones](const auto& entry) {
			return (!onlyDeathZones || entry.second.damage > DEATH_ZONE_DAMAGE) && IsInside(entry.second, pos);
		});
		if (zone == end)
			return false;

		rlz = zone->second;
		return true;
	}

	bool InZone(uint systemId, const Vector& pos, Zone& rlz)
	{
		return FindZone(systemId, pos, rlz, false);
	}

	bool InDeathZone(uint systemId, const Vector& pos, Zone& rlz)
	{
		return FindZone(systemId, pos, rlz, true);
	}

	SystemInfo* GetSystemInfo(uint systemId)
	{
		const auto system = mapSystems.find(systemId);
		return system == mapSystems.end() ? nullptr : &system->second;
	}

	void PrintZones()
	{
		LootableZones zones;
		ReadUniverse(&zones);

		Console::ConInfo("Zone, Commodity, MinLoot, MaxLoot, Difficulty, PosX, PosY, PosZ, SizeX, SizeY, SizeZ");
		for (const auto& [_, zone] : zones)
		{
			Console::ConInfo(std::format("{}, {}, {}, {}, {}, {:.0f}, {:.0f}, {:.0f}, {:.0f}, {:.0f}, {:.0f}",
			    zone.zoneNick,
			    zone.lootNick,
			    zone.iMinLoot,
			    zone.iMaxLoot,
			    zone.iLootDifficulty,
			    zone.pos.x,
			    zone.pos.y,
			    zone.pos.z,
			    zone.size.x,
			    zone.size.y,
			    zone.size.z));
		}
		Console::ConInfo(std::format("Zones={}", zones.size()));
	}
} // namespace Hk::ZoneUtilities
