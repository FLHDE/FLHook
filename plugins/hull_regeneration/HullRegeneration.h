#pragma once

#include <FLHook.hpp>

namespace Plugins::HullRegeneration
{
	/** @brief How much of the hull is repaired each second, in percent, by the class of the ship. */
	struct RepairSpeed final : Reflectable
	{
		float lightFighters = 1.0f;
		float heavyFighters = 1.0f;
		float veryHeavyFighters = 1.0f;
		float freighters = 0.5f;
		float otherShips = 0.1f;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/hull_regeneration.json"; }
		std::map<std::string, RepairSpeed> equipment = {{"armor_scale_10", RepairSpeed()}};
		std::map<std::string, float> npcShips = {{"li_dreadnought", 0.1f}};
		std::map<std::string, float> stations = {{"wplatform", 0.5f}};
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, float> objectSpeeds;   // in percent per second, by the archetype of the NPC or station
		std::map<ClientId, float> players;    // the players in space whose ships repair themselves, with their speed
		std::map<uint, float> damagedObjects; // the same for NPCs and stations that were hit
	};
} // namespace Plugins::HullRegeneration
