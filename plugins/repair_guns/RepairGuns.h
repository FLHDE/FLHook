#pragma once

#include <FLHook.hpp>

namespace Plugins::RepairGuns
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/repair_guns.json"; }

		std::map<std::string, float> guns = {{"co_repair_turret01", 125.0f}};
		SETTING(guns,
		    "How many hull points these guns repair with each hit. They do no damage anymore. The guns have to exist in the game, and missiles don't work.",
		    Pick(GameList::Equipment), Columns("Gun", "Repair"));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		std::map<uint, float> repairs; // the hull points for a hit, by the ammo of the gun
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::RepairGuns
