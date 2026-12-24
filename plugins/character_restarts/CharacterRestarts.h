#pragma once

#include <FLHook.hpp>

namespace Plugins::CharacterRestarts
{
	//! Config data for this plugin
	struct Config final : Reflectable
	{
		//! File path of the json config file
		std::string File() override { return "config/character_restarts.json"; }

		uint maximumCash = 1'000'000;
		int maximumRank = 5;
		std::map<std::wstring, uint> restarts = {{L"example", 100'000}};
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;

		//! The restarts of players who have not left the server yet
		OfflineChanges offlineChanges;
	};
} // namespace Plugins::CharacterRestarts
