#pragma once

#include <FLHook.hpp>
#include <plugin.h>
#include "Features/OfflineChanges.hpp"

namespace Plugins::CharacterRestarts
{
	//! Config data for this plugin
	struct Config final : Reflectable
	{
		//! Players with a cash above this value cannot use the restart command.
		uint maxCash = 1000000;

		//! Players with a rank above this value cannot use the restart command.
		int maxRank = 5;

		//! Where to enable the restarts costing money or being free
		bool enableRestartCost = false;

		//! File path of the json config file
		std::string File() override { return "config/character_restarts.json"; }

		//! A map of restart names and their cost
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
