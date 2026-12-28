#pragma once

#include <FLHook.hpp>

namespace Plugins::Insurance
{
	/** @brief What a player gets back. The ship itself is always repaired, except with None. */
	enum class Cover
	{
		None,
		Equipment,
		Consumables,
		All,
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/insurance.json"; }

		Cover defaultCover = Cover::All;
		SETTING(defaultCover, "What is insured for players who have not chosen anything with /insurance. The ship is always included, except with None.");
	};

	/** @brief Something that a player had when they undocked. */
	struct InsuredItem
	{
		uint archId = 0;
		int count = 0;
		std::string hardpoint; // empty for ammo and everything else that is not mounted
	};

	/** @brief What a player gets back at the next base. */
	struct Contract
	{
		uint deposit = 0;
		std::vector<InsuredItem> items;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::Insurance
