#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <string>

namespace Hk::Personalities
{
	DLL cpp::result<pub::AI::Personality, Error> GetPersonality(const std::string& pilotNickname);
	//! Gives an NPC or a solar a pilot. The state graph decides how it behaves, for example "FIGHTER".
	DLL void SetPilot(uint spaceObj, const std::string& pilotNickname, const std::string& stateGraph);
} // namespace Hk::Personalities
