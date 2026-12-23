#pragma once
#include "Global.hpp"
#include <Tools/Detour.hpp>

/// In debug mode, each hash that the game or FLHook calculates is written to logs/flhook_hashmap.log together with its text.
namespace HashLog
{
	extern FunctionDetour<uint (*)(const char*)> createIdDetour;
	uint CreateIdAndLog(const char* text);

	/// Returns false if hashes should not be logged.
	bool Open();
} // namespace HashLog
