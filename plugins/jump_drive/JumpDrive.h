#pragma once

#include <FLHook.hpp>

namespace Plugins::JumpDrive
{
	/** @brief What a jump drive can do. */
	struct Drive final : Reflectable
	{
		std::string fuel = "commodity_h_fuel";
		SETTING(fuel, "What is needed for each jump. If this is empty, the drive needs no fuel.", Pick(GameList::Goods));

		int fuelAmount = 10;
		SETTING(fuelAmount, "How much fuel each jump needs.", Min(0));

		uint chargeTime = 10;
		SETTING(chargeTime, "How long the drive needs before the ship jumps, in seconds.");

		uint cooldown = 60;
		SETTING(cooldown, "How long it takes after a jump until the next one is possible, in seconds.");

		float range = 100000;
		SETTING(range, "How far a ship can jump, in metres. 0 is for any distance.", Min(0));

		bool usesGates = true;
		SETTING(usesGates, "Lets ships go through jump gates and jump holes from far away, if these are in range.", Title("Can use gates"));
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/jump_drive.json"; }

		std::map<std::string, Drive> drives = {{"cloak_fighter", Drive()}};
		SETTING(drives, "Ships can jump if one of these items is mounted on them.", Pick(GameList::Equipment), Columns("Item"));

		std::vector<std::string> blockedSystems = {"li01"};
		SETTING(blockedSystems, "Jump drives don't work in these systems.", Pick(GameList::Systems));

		float minimumHull = 50;
		SETTING(minimumHull, "How much of the hull must be left to jump, in percent.", Min(0), Max(100));

		bool disruptorsStopCharging = true;
		SETTING(disruptorsStopCharging, "A cruise disruptor that hits the ship stops the drive while it is charging.");

		std::wstring chargingMessage = L"%player is charging a jump drive.";
		SETTING(chargingMessage, "What players within 15K are told. %player is replaced. If this is empty, they are told nothing.");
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
		std::array<Jump, MAX_CLIENT_ID + 1> jumps;
		std::array<mstime, MAX_CLIENT_ID + 1> cooldowns {}; // when the player can jump again, or 0 if they have been told about it
	};
} // namespace Plugins::JumpDrive
