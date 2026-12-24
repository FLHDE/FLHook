#pragma once

#include <FLHook.hpp>

namespace Plugins::Bank
{
	struct Config final : Reflectable
	{
		std::string File() override { return "config/bank.json"; }
		uint cashThreshold = 1'800'000'000;
		std::vector<std::string> blockedSystems;
		std::vector<uint> blockedSystemsHashed;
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
