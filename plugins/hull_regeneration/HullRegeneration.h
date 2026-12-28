#pragma once

#include <FLHook.hpp>

namespace Plugins::HullRegeneration
{
	/** @brief How much of the hull is repaired each second, in percent, by the class of the ship. */
	struct RepairSpeed final : Reflectable
	{
		float lightFighters = 1.0f;
		SETTING(lightFighters, "How much of the hull is repaired each second, in percent. 0 switches it off.");

		float heavyFighters = 1.0f;
		SETTING(heavyFighters, "The same for heavy fighters.");

		float veryHeavyFighters = 1.0f;
		SETTING(veryHeavyFighters, "The same for very heavy fighters.");

		float freighters = 0.5f;
		SETTING(freighters, "The same for freighters.");

		float otherShips = 0.1f;
		SETTING(otherShips, "The same for ships of all other classes, for example from mods.");
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/hull_regeneration.json"; }

		std::map<std::string, RepairSpeed> equipment = {{"armor_scale_10", RepairSpeed()}};
		SETTING(equipment, "Ships of players repair themselves if this is mounted. If there are several, the fastest one counts.", Pick(GameList::Equipment),
		    Columns("Equipment"));

		std::map<std::string, float> npcShips = {{"li_dreadnought", 0.1f}};
		SETTING(npcShips, "NPCs with these ships repair themselves. The number is how much of the hull is repaired each second, in percent.",
		    Pick(GameList::Ships), Columns("Ship", "Repair"));

		std::map<std::string, float> stations = {{"wplatform", 0.5f}};
		SETTING(stations, "The same for stations and other objects in space that can be damaged, for example weapon platforms.",
		    Pick(GameList::SolarArchetypes), Columns("Station", "Repair"));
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
