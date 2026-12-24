#pragma once

#include <FLHook.hpp>

namespace Plugins::CharacterRestarts
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/character_restarts.json"; }

		uint maximumCash = 1'000'000;
		int maximumRank = 5;
		std::map<std::wstring, uint> restarts = {{L"example", 100'000}};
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
