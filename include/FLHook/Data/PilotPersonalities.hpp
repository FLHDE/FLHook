#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>

#include <string>

namespace Hk::Personalities
{
	DLL cpp::result<pub::AI::Personality, Error> GetPersonality(const std::string& pilotNickname);
} // namespace Hk::Personalities
