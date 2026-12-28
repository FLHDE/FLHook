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
		SETTING(penalty, "How much of what they are worth players lose when they die, in percent. For example 5. They never lose more credits than they have.",
		    Min(0), Max(100));

		float killerShare = 0.0f;
		SETTING(killerShare, "How much of what the victim loses the killer gets, in percent.", Min(0), Max(100));

		std::vector<std::string> excludedSystems = {"fp7_system"};
		SETTING(excludedSystems, "Dying costs nothing in these systems.", Pick(GameList::Systems));

		std::map<std::string, float> shipPenalties = {{"ge_fighter", 0.0f}};
		SETTING(shipPenalties, "Ships that cost more or less to lose. They have this penalty in place of the normal one, in percent.", Pick(GameList::Ships),
		    Columns("Ship", "Penalty"));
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
