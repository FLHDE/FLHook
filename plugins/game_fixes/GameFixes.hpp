#pragma once

#include <FLHook.hpp>

namespace Plugins::GameFixes
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/game_fixes.json"; }

		bool syncShields = true;
		SETTING(syncShields, "Players see at once if the shield of a ship or station that comes into view is down or damaged. Otherwise it looks full.");

		bool syncEngines = true;
		SETTING(syncEngines,
		    "The server knows how fast the engine of each player runs and whether it is off, which it needs for the power of the ship. Players also see "
		    "that a ship which comes into view is in cruise.");

		bool endCruiseAtGates = true;
		SETTING(endCruiseAtGates, "Ships leave cruise when they fly into a jump gate or jump hole, and stand still when they arrive.");

		bool abortMissions = true;
		SETTING(abortMissions, "The mission of a player ends when they select another character or leave the server.");

		bool limitNanobots = true;
		SETTING(limitNanobots,
		    "If a new ship has room for fewer nanobots or shield batteries, the player gets back the price of those that are too many. Otherwise a ship that "
		    "can't have any keeps all of them.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;

		std::map<uint, std::string> characters; // the file of the last character of each player
		std::map<uint, uint> boughtShips;       // the type of the ship that a player has just bought, until its equipment arrives
	};
} // namespace Plugins::GameFixes
