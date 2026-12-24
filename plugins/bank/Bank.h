#pragma once

#include <FLHook.hpp>

namespace Plugins::Bank
{
	struct Config final : Reflectable
	{
		std::string File() override { return "config/bank.json"; }
		uint maximumCharacterValue = 1'800'000'000;
		std::vector<std::string> blockedSystems = {"fp7_system"};
		uint minimumPlayTime = 0;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		std::vector<uint> blockedSystems;
		SQLite::Database sql = SqlHelpers::Create("banks.sqlite");
	};
} // namespace Plugins::Bank
