#pragma once

#include <FLHook.hpp>

namespace Plugins::Bank
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/bank.json"; }

		uint maximumCharacterValue = 1'800'000'000;
		SETTING(maximumCharacterValue,
		    "Withdrawals are refused if they would bring the total value of a character (credits, ship and cargo) above this. Characters are corrupted at "
		    "around 2 billion, so that limit applies even if this is higher or 0.");

		std::vector<std::string> blockedSystems = {"fp7_system"};
		SETTING(blockedSystems, "Credits can't be deposited or withdrawn in these systems.", Pick(GameList::Systems));

		uint minimumPlayTime = 0;
		SETTING(minimumPlayTime,
		    "How many minutes a character must have been played before it can use the bank, for example 60. This stops players from making new characters just "
		    "to bank their starting credits. 0 switches it off.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		std::vector<uint> blockedSystems;
		SQLite::Database sql = SqlHelpers::Create("banks.sqlite");
	};
} // namespace Plugins::Bank
