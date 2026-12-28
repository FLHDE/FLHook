#pragma once

#include <FLHook.hpp>

namespace Plugins::BountyHunt
{
	/** @brief A bounty on a player. */
	struct BountyHunt
	{
		uint targetId = 0;
		std::wstring target;
		std::wstring initiator;
		int cash = 0;
		mstime end = 0;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/bounty_hunt.json"; }

		int minimumLevel = 0;
		SETTING(minimumLevel, "Players below this level can't be hunted. 0 switches it off.");

		Range huntTime = {1, 240};
		SETTING(huntTime, "The shortest and the longest time that players can choose for a hunt, in minutes.");

		int defaultHuntTime = 30;
		SETTING(defaultHuntTime, "How long a hunt takes if the player doesn't choose it, in minutes.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::vector<BountyHunt> bountyHunt;
	};
} // namespace Plugins::BountyHunt
