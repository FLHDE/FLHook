#pragma once

#include <FLHook.hpp>
#include <ranges>
#include "../npc_control/NPCControl.h"
#include "../solar_control/SolarControl.h"

namespace Plugins::StartupSolars
{

	//! Additional data for formations to spawn from solarFamilies
	struct SolarFormation final : Reflectable
	{
		std::wstring formation;
		std::map<std::wstring, int> npcs;
		int spawnWeight = 0;
	};

	//! Positional data for SolarFamily
	struct Position final : Reflectable
	{
		std::vector<float> location;
		std::string system;
	};

	//! A SolarFamily struct that contains grouped formations and potential spawn locations
	struct SolarFamily final : Reflectable
	{
		std::string name;
		std::vector<SolarFormation> solarFormations;
		std::vector<Position> spawnLocations;
		int spawnChance = 0;
		int spawnQuantity = 0;
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/startup_solars.json"; }
		std::vector<SolarFamily> solarFamilies;
	};

	//! Global data for this plugin
	struct Global
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
		Plugins::NPCControl::NpcCommunicator* npcCommunicator = nullptr;
		Plugins::SolarControl::SolarCommunicator* solarCommunicator = nullptr;
		bool pluginActive = true;
		bool firstRun = true;
	};
} // namespace Plugins::StartupSolars
