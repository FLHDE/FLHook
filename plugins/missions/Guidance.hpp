#pragma once
#include "RunningMissions.hpp"

/** @brief What missions tell and show to players. */
namespace Plugins::Missions
{
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The radio
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Lets somebody say something on the radio.
	 * @param mission The mission.
	 * @param comm What they say.
	 * @param activator Who has met the condition.
	 */
	void SendComm(Mission& mission, const Comm& comm, const Member& activator);

	/**
	 * @brief Starts a dialog.
	 * @param mission The mission.
	 * @param name The name of the dialog.
	 * @param activator Who has met the condition.
	 */
	void StartDialog(Mission& mission, uint name, const Member& activator);

	/**
	 * @brief Lets dialogs go on after a message is over, and ends messages that nobody has heard.
	 * @param mission The mission.
	 * @param completed The name of the message that is over, or 0.
	 */
	void ContinueDialogs(Mission& mission, uint completed);

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The way
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Shows a player what to do and where to fly to.
	 * @param mission The mission.
	 * @param client The player.
	 * @param objective What they have to do.
	 */
	void SetObjective(Mission& mission, ClientId client, const Objective& objective);

	/**
	 * @brief Takes the objective from a player.
	 * @param mission The mission.
	 * @param client The player.
	 */
	void ClearObjective(const Mission& mission, ClientId client);

	/**
	 * @brief Shows players the way again if it has changed, for example because they have flown somewhere else or have got to another system.
	 * @param mission The mission.
	 */
	void UpdateObjectives(Mission& mission);

	/**
	 * @brief Called when a player enters a trade lane. The way goes on from its exit then.
	 * @param mission The mission.
	 * @param client The player.
	 * @param ring Where the player has entered it.
	 */
	void EnterTradelane(Mission& mission, ClientId client, uint ring);

	/**
	 * @brief Sets the waypoints of a player, like the player can do it on the map.
	 * @param mission The mission.
	 * @param client The player.
	 * @param target Where the player should fly to. Without a system, the waypoints are removed.
	 */
	void SetWaypoints(const Mission& mission, ClientId client, const Objective& target);

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The mission board
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Offers a mission on the boards of its bases.
	 * @param definition The mission.
	 * @param delay After how many seconds it is there.
	 */
	void OfferMission(const Definition& definition, float delay = 0);

	/**
	 * @brief Offers a mission again after it is over, if it should be.
	 * @param mission The mission.
	 */
	void OfferAgain(const Mission& mission);

	/**
	 * @brief Called when the server has sent a mission of the game for the mission board. Finds the numbers that are in use.
	 * @param client The player.
	 * @param offer The mission.
	 * @param size The size of the data.
	 */
	void AfterSendOffer(ClientId& client, void*& offer, uint& size);

	/**
	 * @brief Called before the list of a mission board is complete. Adds our missions to it.
	 * @param client The player.
	 * @param base The base.
	 */
	void CompleteBoard(ClientId& client, uint& base);

	/**
	 * @brief Called when a player answers to an offer.
	 * @param number The number of the mission on the board.
	 * @param origin Where the offer comes from.
	 * @param isAccepted Whether they accept it.
	 * @param client The player.
	 */
	void MissionResponse(uint& number, ulong& origin, bool& isAccepted, ClientId& client);

	/**
	 * @brief Called when a player gives up their mission.
	 * @param client The player.
	 * @param mission The number of the mission.
	 */
	void AbortMission(ClientId& client, uint& mission);
} // namespace Plugins::Missions
