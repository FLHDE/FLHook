#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <string>

namespace Hk::Personalities
{
	/**
	 * @brief Finds a pilot of the game, which is how an NPC flies and fights.
	 * @param pilotNickname The nickname of the pilot, in upper or lower case.
	 * @return The pilot, or an error.
	 */
	DLL cpp::result<pub::AI::Personality, Error> GetPersonality(const std::string& pilotNickname);

	/**
	 * @brief Finds what a pilot does, for example whom it attacks first. Missions can give this to their pilots instead of what they normally do.
	 * @param nickname The nickname of the job.
	 * @return The job, or an error if there is none with this nickname.
	 */
	DLL cpp::result<pub::AI::Personality::JobStruct, Error> GetJob(const std::string& nickname);

	/**
	 * @brief Gives an NPC or a solar a pilot. If there is no such pilot, that is only written to the log.
	 * @param spaceId The NPC or the solar.
	 * @param pilotNickname The nickname of the pilot, in upper or lower case.
	 * @param stateGraph Decides how it behaves, for example "FIGHTER".
	 */
	DLL void SetPilot(uint spaceId, const std::string& pilotNickname, const std::string& stateGraph);

	/**
	 * @brief Decides how an NPC or a solar behaves. This is for pilots that are not exactly like one of the game.
	 * @param spaceId The NPC or the solar.
	 * @param personality How it flies and fights.
	 * @param stateGraph Decides how it behaves, for example "FIGHTER".
	 * @param type Whether it is on its own or follows a leader.
	 */
	DLL void SetPersonality(
	    uint spaceId, const pub::AI::Personality& personality, const std::string& stateGraph, pub::StateGraph::Type type = pub::StateGraph::TYPE_STANDARD);
} // namespace Hk::Personalities
