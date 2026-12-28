#pragma once

#include <FLHook.hpp>
#include <ranges>
#include "../npc_control/NPCControl.hpp"
#include "../solar_control/SolarControl.hpp"

namespace Plugins::StartupSolars
{

	/** @brief A formation from the settings of solar_control, together with NPCs from the settings of npc_control. */
	struct Formation final : Reflectable
	{
		std::wstring formation = L"example";
		SETTING(formation, "One of the formations from the settings of Solar Control.", PickFrom("config/solar_control.json#formations"));

		std::map<std::wstring, int> npcs = {{L"example", 2}};
		SETTING(npcs, "Which of the NPCs from the settings of NPC Control appear with it, and how many of each.", PickFrom("config/npc_control.json#npcs"),
		    Columns("NPC", "Count"));

		int weight = 1;
		SETTING(weight, "How likely this formation is, compared to the others. With 2, it is twice as likely as with 1.");
	};

	/** @brief A place where a formation can be. */
	struct Location final : Reflectable
	{
		std::string system = "li01";
		SETTING(system, "The system.", Pick(GameList::Systems));

		Vector position = {-30000, 0, -25000};
		SETTING(position, "Where it is in the system, in metres from the middle. y is the height.");
	};

	/** @brief Formations of which some are chosen, and the places where they can be. */
	struct Family final : Reflectable
	{
		std::string name = "Example";
		SETTING(name, "Any name, which only helps to find this in the list.");

		std::vector<Formation> formations = {Formation()};
		SETTING(formations, "What can appear.");

		std::vector<Location> locations = {Location()};
		SETTING(locations, "Where it can appear. Each place is only used once.");

		int chance = 0;
		SETTING(chance, "How likely it is that anything of this appears, in percent. With 0 it never does.", Min(0), Max(100));

		int count = 1;
		SETTING(count, "How many formations appear.");
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/startup_solars.json"; }

		std::vector<Family> families = {Family()};
		SETTING(families, "Formations of solars with NPCs that appear in random places when the first player logs in after the start of the server.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		Plugins::NPCControl::NpcCommunicator* npcCommunicator = nullptr;
		Plugins::SolarControl::SolarCommunicator* solarCommunicator = nullptr;
		bool isFirstLogin = false; // since the server has started
	};
} // namespace Plugins::StartupSolars
