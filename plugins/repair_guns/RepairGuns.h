#pragma once

#include <FLHook.hpp>

namespace Plugins::RepairGuns
{
	//! Configurable fields for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/repair_guns.json"; }
		std::map<std::string, float> guns = {{"co_repair_turret01", 125.0f}};
	};

	//! Global data for this plugin
	struct Global final
	{
		std::map<uint, float> repairs; // the hull points for a hit, by the ammo of the gun
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::RepairGuns
