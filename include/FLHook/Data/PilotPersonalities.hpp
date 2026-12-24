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
	 * @brief Gives an NPC or a solar a pilot. If there is no such pilot, that is only written to the log.
	 * @param spaceObj The NPC or the solar.
	 * @param pilotNickname The nickname of the pilot, in upper or lower case.
	 * @param stateGraph Decides how it behaves, for example "FIGHTER".
	 */
	DLL void SetPilot(uint spaceObj, const std::string& pilotNickname, const std::string& stateGraph);
} // namespace Hk::Personalities
