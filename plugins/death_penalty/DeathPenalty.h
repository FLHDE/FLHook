#pragma once

#include <FLHook.hpp>

namespace Plugins::DeathPenalty
{
	/** @brief What is known about a player. */
	struct CLIENT_DATA
	{
		bool bDisplayDPOnLaunch = true;
		uint DeathPenaltyCredits = 0;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/death_penalty.json"; }
		float penalty = 0.0f;
		float killerShare = 0.0f;
		std::vector<std::string> excludedSystems = {"fp7_system"};
		std::map<std::string, float> shipPenalties = {{"ge_fighter", 0.0f}};
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		std::vector<uint> excludedSystems;
		std::map<uint, float> shipPenalties;

		std::map<uint, CLIENT_DATA> MapClients;

		Config config;

		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::DeathPenalty
