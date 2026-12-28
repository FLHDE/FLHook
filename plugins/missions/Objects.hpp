#pragma once
#include "RunningMissions.hpp"

/** @brief What missions do with ships and solars. */
namespace Plugins::Missions
{
	/**
	 * @brief Creates a solar of a mission.
	 * @param mission The mission.
	 * @param name Its name.
	 * @param position Where it is, if this is not the place in the mission file.
	 * @param rotation How it is turned, if this is not what is in the mission file.
	 */
	void SpawnSolar(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation);

	/**
	 * @brief Creates an NPC of a mission.
	 * @param mission The mission.
	 * @param name Its name.
	 * @param position Where it is, if this is not the place in the mission file.
	 * @param rotation How it is turned, if this is not what is in the mission file.
	 * @return The ship, or 0 if it is not possible.
	 */
	uint SpawnShip(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation);

	/**
	 * @brief Creates the NPCs of a formation.
	 * @param mission The mission.
	 * @param name The name of the formation in the mission.
	 * @param position Where it is, if this is not the place in the mission file.
	 * @param rotation How it is turned, if this is not what is in the mission file.
	 * @return The ship of the leader, or 0 if it is not possible.
	 */
	uint SpawnFormation(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation);

	/**
	 * @brief Lets NPCs fly together.
	 * @param mission The mission.
	 * @param formation The formation of the game.
	 * @param names The names of the NPCs. The first one is the leader.
	 */
	void FormUp(Mission& mission, uint formation, const std::vector<uint>& names);

	/**
	 * @brief Lets an NPC leave its formation. If it is the leader, this is the end of the formation.
	 * @param mission The mission.
	 * @param ship The ship of the NPC.
	 */
	void BreakFormation(Mission& mission, uint ship);

	/**
	 * @brief Decides how long an object remains after all players have left.
	 * @param object The object.
	 * @param seconds The time in seconds. A negative one means forever.
	 */
	void SetLifeTime(uint object, float seconds);

	/** @brief Called every second. Lets objects disappear whose life time is over. */
	void CountLifeTimes();

	/**
	 * @brief Gives a list of orders to an NPC. It forgets the ones that it had.
	 * @param mission The mission.
	 * @param ship The ship of the NPC.
	 * @param orders The name of the list. With 0, the NPC does what it wants.
	 */
	void GiveOrders(Mission& mission, uint ship, uint orders);

	/**
	 * @brief Gives the next orders to all NPCs that have done the last ones.
	 * @param mission The mission.
	 */
	void ContinueOrders(Mission& mission);
} // namespace Plugins::Missions
