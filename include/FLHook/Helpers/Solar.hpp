#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <string>
#include <utility>

/** @brief What an ID belongs to. */
enum class IdType
{
	Client,
	Ship,
	Solar,
	Equip,
	Arch,
	Reputation
};

namespace Hk::Solar
{
	/**
	 * @brief Checks whether something is in space. What was destroyed still has a system and a position for a moment, but does not count.
	 * @param spaceId The object in space. It can be 0.
	 * @return True if that is the case.
	 */
	DLL bool Exists(uint spaceId);

	/**
	 * @brief Finds the system of an object in space.
	 * @param spaceId The object in space.
	 * @return The system, or an error.
	 */
	DLL cpp::result<const SystemId, Error> GetSystemBySpaceId(uint spaceId);

	/**
	 * @brief Finds where something is.
	 * @param id A client ID, or an object in space.
	 * @param type Which of the two it is.
	 * @return The position and the rotation, or an error if it is not in space, for example because it was destroyed.
	 */
	DLL cpp::result<std::pair<Vector, Matrix>, Error> GetLocation(uint id, IdType type);

	/**
	 * @brief Finds the next jump gate or jump hole on the shortest way to another system.
	 * @param from The system where the way begins.
	 * @param to The other system.
	 * @return The jump gate or jump hole, or 0 if there is no way.
	 */
	DLL uint FindNextJump(SystemId from, SystemId to);

	/**
	 * @brief Creates a solar, and tells the players about it. Unlike pub::SpaceObj::CreateSolar, it works in a system that nobody has visited yet, and the
	 * players also see the loadout.
	 * @param info The description of the solar. Its nickname has to be a new one.
	 * @return The solar, or 0 if it is not possible.
	 */
	DLL uint Create(pub::SpaceObj::SolarInfo& info);

	/**
	 * @brief Creates the names and the faction that an NPC or a solar is created with.
	 * @param name What the scanner shows. If it is empty, that is the name of the pilot.
	 * @param pilot The name of the pilot. For a solar, it is the same as the name.
	 * @param faction The nickname of the faction. It can be empty.
	 * @return The reputation, for the description of the NPC or the solar.
	 */
	DLL int CreateReputation(const FmtStr& name, const FmtStr& pilot, const std::string& faction);

	/**
	 * @brief Finds the mass of an object in space.
	 * @param spaceId The object in space.
	 * @return The mass, or an error.
	 */
	DLL cpp::result<float, Error> GetMass(uint spaceId);

	/**
	 * @brief Finds how an object in space moves.
	 * @param spaceId The object in space.
	 * @return The velocity, and how fast it turns, or an error.
	 */
	DLL cpp::result<std::pair<Vector, Vector>, Error> GetMotion(uint spaceId);

	/**
	 * @brief Finds the type of an object in space.
	 * @param spaceId The object in space.
	 * @return One of the values that start with OBJ_, or an error.
	 */
	DLL cpp::result<uint, Error> GetType(uint spaceId);

	/**
	 * @brief Finds a base by its nickname, or by its name or a part of it.
	 * @param targetBaseName The name.
	 * @return The base, or an error.
	 */
	DLL cpp::result<Universe::IBase*, Error> GetBaseByWildcard(const std::wstring& targetBaseName);

	/**
	 * @brief Finds the faction that a base belongs to.
	 * @param solarId The base as an object in space.
	 * @return The ID of the faction, or an error.
	 */
	DLL cpp::result<uint, Error> GetAffiliation(BaseId solarId);

	/**
	 * @brief Finds what a good costs at a base.
	 * @param baseId The base.
	 * @param goodId The ID of the good.
	 * @return The price, or an error.
	 */
	DLL cpp::result<float, Error> GetCommodityPrice(BaseId baseId, GoodId goodId);
} // namespace Hk::Solar
