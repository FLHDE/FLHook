#pragma once

#include <FLHook.hpp>
#include <plugin.h>

namespace Plugins::Bank
{
	struct Config final : Reflectable
	{
		std::string File() override { return "config/bank.json"; }

		//! Withdrawals that would take the total value of a character (credits, ship and cargo) above this are refused.
		//! Characters are corrupted at around 2 billion, so that limit applies even if this is higher or 0.
		uint cashThreshold = 1'800'000'000;

		//! Credits cannot be deposited or withdrawn in these systems.
		std::vector<std::string> blockedSystems;
		std::vector<uint> blockedSystemsHashed;

		//! How many seconds a character must have been played for before it can deposit or withdraw. This stops players from
		//! making new characters just to bank their starting credits.
		uint minimumTime = 0;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		SQLite::Database sql = SqlHelpers::Create("banks.sqlite");
	};
} // namespace Plugins::Bank
