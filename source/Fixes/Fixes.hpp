#pragma once
#include "Global.hpp"

/**
 * @brief Corrects mistakes of the game, with a file for each topic. The functions here are called by the hooks in the folder Hooks. They do nothing if the
 * setting that belongs to them is off, and never throw. Those that replace a function of the game are in ReplacedFunctions.hpp.
 */
namespace Fixes
{
	// Shields.cpp

	/**
	 * @brief Tells a player about the shield of something that has just come into view, because the game forgets to do that. The player would see a full one.
	 * @param client The player.
	 * @param spaceId The ship or solar.
	 */
	void SendShield(ClientId client, uint spaceId);

	// Engines.cpp

	/**
	 * @brief Tells a player if a ship that has just come into view is in cruise, because the game forgets to do that.
	 * @param client The player.
	 * @param shipId The ship.
	 */
	void SendCruise(ClientId client, uint shipId);

	/**
	 * @brief Lets the server know how fast a ship wants to fly. It ignores that, but needs it for the power of the ship.
	 * @param update What the player has sent about their ship.
	 */
	void SetThrottle(const SSPObjUpdateInfo& update);

	/**
	 * @brief Called when the engine of a ship is switched off. It must not use power anymore.
	 * @param shipId The ship.
	 */
	void StopEngine(uint shipId);

	/**
	 * @brief Called when a player starts cruise. An engine that was off goes on again then, but the game does not tell the server.
	 * @param client The player.
	 * @param shipId The ship.
	 */
	void StartEngineForCruise(ClientId client, uint shipId);

	// JumpGates.cpp

	/**
	 * @brief Called when a ship may dock. Ends cruise if it flies into a jump gate or jump hole, because it would still be in cruise in the next system.
	 * @param shipId The ship.
	 * @param target Where it docks.
	 */
	void EndCruiseAtGate(uint shipId, uint target);

	/**
	 * @brief Stops a ship that has come out of a jump gate or jump hole. The game would let it fly on with the throttle from before.
	 * @param shipId The ship.
	 */
	void StopAfterJump(uint shipId);

	// Missions.cpp

	/**
	 * @brief Ends the mission of a player, if there is one. The game would let it go on after they have left or have selected another character.
	 * @param client The player.
	 */
	void AbortMission(ClientId client);

	// ShipPurchase.cpp

	/**
	 * @brief Called when a player buys something. Remembers which ship it is, until its equipment arrives.
	 * @param purchase What they buy.
	 * @param client The player.
	 */
	void RememberBoughtShip(const SGFGoodBuyInfo& purchase, ClientId client);

	/**
	 * @brief Called when the equipment of a player changes. If they have just bought a ship, they get back the price of the nanobots and shield batteries for
	 * which it has no room.
	 * @param equipment What they had before and what belongs to the ship. What has no room is taken out.
	 * @param client The player.
	 */
	void RemoveExcessNanobots(EquipDescList& equipment, ClientId client);
} // namespace Fixes
