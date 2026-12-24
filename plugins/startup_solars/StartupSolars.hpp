#pragma once

#include <FLHook.hpp>
#include <ranges>
#include "../npc_control/NPCControl.h"
#include "../solar_control/SolarControl.h"

namespace Plugins::StartupSolars
{

	/** @brief A formation from the settings of solar_control, together with NPCs from the settings of npc_control. */
	struct Formation final : Reflectable
	{
		std::wstring formation = L"example";
		std::map<std::wstring, int> npcs = {{L"example", 2}};
		int weight = 1;
	};

	/** @brief A place where a formation can be. */
	struct Location final : Reflectable
	{
		std::string system = "li01";
		Vector position = {-30000, 0, -25000};
	};

	/** @brief Formations of which some are chosen, and the places where they can be. */
	struct Family final : Reflectable
	{
		std::string name = "Example";
		std::vector<Formation> formations = {Formation()};
		std::vector<Location> locations = {Location()};
		int chance = 0;
		int count = 1;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/startup_solars.json"; }
		std::vector<Family> families = {Family()};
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
