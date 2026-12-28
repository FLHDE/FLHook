#pragma once
#include "Missions.hpp"

/** @brief What the files with the actions of triggers share. */
namespace Plugins::Missions
{
	// Reads the values of an action
	using ActionReader = std::function<Action(Values&)>;

	// By the names of the actions, in lower case and without the "Act_"
	using ActionReaders = std::map<std::string, ActionReader>;

	/**
	 * @brief The actions for triggers and missions.
	 * @return Their readers.
	 */
	const ActionReaders& GetTriggerActions();

	/**
	 * @brief The actions for what players own.
	 * @return Their readers.
	 */
	const ActionReaders& GetPlayerActions();

	/**
	 * @brief The actions for what players see and hear.
	 * @return Their readers.
	 */
	const ActionReaders& GetMessageActions();

	/**
	 * @brief The actions for things in space.
	 * @return Their readers.
	 */
	const ActionReaders& GetSpaceActions();

	/**
	 * @brief Creates an action that does something for players.
	 * @param label Which players. Everything else with this label is left out.
	 * @param action What it does for each of them.
	 * @return The action.
	 */
	Action ForPlayers(uint label, const std::function<void(Mission&, ClientId)>& action);

	/**
	 * @brief Creates an action that does something with things in space.
	 * @param name Their name or label.
	 * @param withPlayers Whether the ships of players count as well.
	 * @param action What it does with each of them.
	 * @return The action.
	 */
	Action ForObjects(uint name, bool withPlayers, const std::function<void(Mission&, uint)>& action);

	/**
	 * @brief Reads the ID of something that has to exist in the game.
	 * @param values The values.
	 * @param what What it is, for the message if it does not exist.
	 * @param exists Checks whether it exists.
	 * @return The ID.
	 */
	uint ReadId(Values& values, const char* what, const std::function<bool(uint)>& exists);
} // namespace Plugins::Missions
