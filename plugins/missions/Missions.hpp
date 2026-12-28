#pragma once
#include "GameFiles.hpp"
#include "Guidance.hpp"
#include "Objects.hpp"
#include "Values.hpp"

#include <deque>

/**
 * @brief Missions that server owners write in ini files. What happens is always the same: The hooks only write down events. Once per update of the server,
 * all active triggers get to see them, and a trigger whose condition is met executes its actions. So nothing of a mission happens in the middle of a
 * function of the game.
 */
namespace Plugins::Missions
{
	using Hk::Message::CreateText;
	using Hk::Solar::Exists;

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/missions.json"; }

		std::string folder = "config/missions";
		SETTING(folder,
		    "The folder with the files of the missions. The page about this plugin in the guide tells what is in them. .reloadplugin missions reads them "
		    "again, and ends all missions.",
		    FilePath());

		bool showTriggers = false;
		SETTING(showTriggers, "Writes in the console what triggers do. This helps to write a mission.");
	};

	/** @brief What a player has seen when they looked at a mission board. */
	struct Board final
	{
		uint base = 0;
		std::map<uint, std::string> missions; // our missions by their numbers on the board
	};

	/** @brief What a player was doing when the plugin looked the last time. */
	struct PlayerState final
	{
		bool isOnline = false;
		uint base = 0;
		uint ship = 0;
		uint system = 0;
		uint group = 0;
		std::vector<uint> others; // in the group
		Way arrival = Way::Spawn; // how the player gets into space the next time
	};

	/** @brief How long something remains after all players have left. */
	struct LifeTime final
	{
		float total = 0;
		float left = 0;
		uint leader = 0; // of its formation. All of them disappear together.
	};

	/** @brief Who has attacked something last. */
	struct Attack final
	{
		Member attacker;
		bool isDeadly = false;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;

		bool mustLoad = false; // the files, at the next update of the server
		std::list<Definition> definitions;
		std::list<Mission> missions;
		uint lastMission = 100'000; // The game counts its own missions from 1

		std::deque<Event> events;
		mstime lastCheck = 0;
		std::array<PlayerState, MAX_CLIENT_ID + 1> players;
		std::set<uint> objects;             // of all running missions
		std::map<uint, Attack> attacks;     // on these objects, and on the ships of players
		std::map<uint, LifeTime> lifeTimes; // of objects of missions, also after the mission is over
		uint createdSolars = 0;

		std::map<const Definition*, mstime> offers; // on the boards, and since when they are there
		std::map<uint, uint> lastNumbers;           // the highest number that the game has given to a mission on the board of each base
		std::array<Board, MAX_CLIENT_ID + 1> boards;
	};

	extern const std::unique_ptr<Global> global;
} // namespace Plugins::Missions
