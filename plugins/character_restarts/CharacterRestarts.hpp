#pragma once

#include <FLHook.hpp>

namespace Plugins::CharacterRestarts
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/character_restarts.json"; }

		uint maximumCash = 1'000'000;
		SETTING(maximumCash, "Characters with more credits than this can't be restarted. 0 switches it off.");

		int maximumRank = 5;
		SETTING(maximumRank, "Characters with a higher rank than this can't be restarted. 0 switches it off.");

		std::map<std::wstring, uint> restarts = {{L"example", 100'000}};
		SETTING(restarts,
		    "The restarts that players can choose with /restart, and what each costs. Each needs a character file with its name in the folder "
		    "config\\restarts, for example example.fl.",
		    Columns("Restart", "Cost"));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;

		// The restarts of players who have not left the server yet
		OfflineChanges offlineChanges;
	};
} // namespace Plugins::CharacterRestarts
