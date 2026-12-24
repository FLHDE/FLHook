#pragma once

#include <FLHook.hpp>

namespace Plugins::JumpDrive
{
	/** @brief What a jump drive can do. */
	struct Drive final : Reflectable
	{
		std::string fuel = "commodity_h_fuel";
		int fuelAmount = 10;
		uint chargeTime = 10;
		uint cooldown = 60;
		float range = 100000;
		bool usesGates = true;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/jump_drive.json"; }
		std::map<std::string, Drive> drives = {{"cloak_fighter", Drive()}};
		std::vector<std::string> blockedSystems = {"li01"};
		float minimumHull = 50;
		bool disruptorsStopCharging = true;
		std::wstring chargingMessage = L"%player is charging a jump drive.";
	};

	/** @brief A jump that a player has started. */
	struct Jump final
	{
		uint ship = 0; // 0 if there is none
		Drive drive;
		uint target = 0; // an object, or 0 for a position
		Vector position {};
		mstime time = 0; // when the drive is charged
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::vector<uint> blockedSystems;
		std::array<Jump, MaxClientId + 1> jumps;
		std::array<mstime, MaxClientId + 1> cooldowns {}; // when the player can jump again, or 0 if they have been told about it
	};
} // namespace Plugins::JumpDrive
