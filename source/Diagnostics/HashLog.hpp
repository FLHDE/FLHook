#pragma once
#include "Global.hpp"

/** @brief In debug mode, each hash that the game or FLHook calculates is written to logs/flhook_hashmap.log together with its text. */
namespace HashLog
{
	extern FunctionDetour<uint (*)(const char*)> createIdDetour;

	/**
	 * @brief Replaces CreateID of the game, and logs each text once with its hash.
	 * @param text The text.
	 * @return The hash.
	 */
	uint CreateIdAndLog(const char* text);

	/**
	 * @brief Opens the log for hashes, which only exists in debug mode.
	 * @return False if hashes should not be logged.
	 */
	bool Open();
} // namespace HashLog
