#pragma once
#include "Definitions.hpp"

/** @brief What missions need from the files of the game. */
namespace Plugins::Missions
{
	/** @brief Reads the files of the game that the functions below need, if this has not happened yet. */
	void ReadGameFiles();

	/**
	 * @brief Reads how difficult an NPC is.
	 * @param text The text, for example 5 or d5.
	 * @return The level, or nothing if the text is none.
	 */
	std::optional<int> ReadLevel(std::string_view text);

	/**
	 * @brief Finds the places of the ships in a formation of the game.
	 * @param formation The formation.
	 * @return The places. The first one is that of the leader. There are none if there is no such formation.
	 */
	const std::vector<Vector>& GetFormation(uint formation);

	/**
	 * @brief Finds a kind of NPC of the game.
	 * @param name Its name.
	 * @return The kind of NPC, or null if there is none.
	 */
	const ShipDefinition* GetShipOfGame(uint name);

	/**
	 * @brief Changes the reputation of a player with a faction, and with its friends and enemies as well.
	 * @param client The player.
	 * @param faction The nickname of the faction.
	 * @param change How much it changes.
	 */
	void ChangeReputation(ClientId client, const std::string& faction, float change);

	/**
	 * @brief Finds how much an event changes the reputation with a faction in the game.
	 * @param faction The nickname of the faction.
	 * @param event The event, for example object_destruction.
	 * @return The change.
	 */
	float GetReputationChange(const std::string& faction, const std::string& event);
} // namespace Plugins::Missions
