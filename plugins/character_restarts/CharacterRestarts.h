#pragma once

#include <FLHook.hpp>

namespace Plugins::CharacterRestarts
{
	//! Config data for this plugin
	struct Config final : Reflectable
	{
		uint maxCash = 1000000;
		int maxRank = 5;
		bool enableRestartCost = false;

		//! File path of the json config file
		std::string File() override { return "config/character_restarts.json"; }
		std::map<std::wstring, uint> availableRestarts;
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
