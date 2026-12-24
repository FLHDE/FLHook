/**
 * @date April, 2024
 * @author IrateRedKite
 * @defgroup StartupSolars Startup Solars
 * @brief
 * This plugin allows server owners to specify startupSolars with more finesse, allowing for mutually exclusive spawns
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * None
 *
 * @paragraph optional Optional Plugin Dependencies
 * Solar Control and NPC Control
 */

// This is free software; you can redistribute it and/or modify it as
// you wish without restriction. If you do then I would appreciate
// being notified and/or mentioned somewhere.

// Includes
#include "StartupSolars.hpp"

namespace Plugins::StartupSolars
{
	const auto global = std::make_unique<Global>();

	static const Formation& ChooseFormation(const Family& family)
	{
		std::vector<int> weights;
		std::ranges::transform(family.formations, std::back_inserter(weights), &Formation::weight);
		return family.formations[Hk::Math::RandomIndex(weights)];
	}

	// Put things that are performed on plugin load here!
	void LoadSettings()
	{
		// Load JSON config
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(std::move(config));

		// Set the npcCommunicator and solarCommunicator interfaces and check if they are availlable
		global->npcCommunicator =
		    static_cast<Plugins::NPCControl::NpcCommunicator*>(PluginCommunicator::ImportPluginCommunicator(Plugins::NPCControl::NpcCommunicator::pluginName));

		global->solarCommunicator = static_cast<Plugins::SolarControl::SolarCommunicator*>(
		    PluginCommunicator::ImportPluginCommunicator(Plugins::SolarControl::SolarCommunicator::pluginName));

		// Prevent the plugin from progressing further and disable all functions if either interface is not found.
		if (!global->npcCommunicator)
		{
			Console::ConErr(std::format("npc_control.dll not found. The plugin is required for this module to function."));
			global->pluginActive = false;
		}

		if (!global->solarCommunicator)
		{
			Console::ConErr(std::format("solar_control.dll not found. The plugin is required for this module to function."));
			global->pluginActive = false;
		}

		if (!global->pluginActive)
		{
			Console::ConErr(std::format("Critical components of Startup Solars were not found or were configured incorrectly. The plugin has been disabled."));
			return;
		}

		Console::ConDebug(std::format("Loaded {} families of formations", global->config->families.size()));
	}

	// We have to spawn here since the Startup/LoadSettings hooks are too early
	void Login([[maybe_unused]] struct SLoginInfo const& loginInfo, [[maybe_unused]] const uint& client)
	{
		if (!global->pluginActive || !global->firstRun)
		{
			return;
		}

		for (const auto& family : global->config->families)
		{
			if (Hk::Math::RandomInt(1, 100) > family.chance || family.formations.empty())
				continue;

			auto locations = family.locations; // each is only used once
			for (int i = 0; i < family.count && !locations.empty(); i++)
			{
				const auto location = locations.begin() + Hk::Math::RandomInt(0, locations.size() - 1);
				const auto position = location->position;
				const uint system = CreateID(location->system.c_str());
				locations.erase(location);

				const auto& formation = ChooseFormation(family);
				global->solarCommunicator->CreateSolarFormation(formation.formation, position, system);
				for (const auto& [npc, count] : formation.npcs)
				{
					for (int j = 0; j < count; j++)
						global->npcCommunicator->CreateNpc(npc, position, EulerMatrix({0, 0, 0}), system, true);
				}
			}
		}

		global->firstRun = false;
	}

} // namespace Plugins::StartupSolars

using namespace Plugins::StartupSolars;
REFL_AUTO(type(Formation),
    field(formation, AttrPickFrom("config/solar_control.json#formations"), AttrHelp("One of the formations from the settings of Solar Control.")),
    field(npcs, AttrPickFrom("config/npc_control.json#npcs"), AttrColumns("NPC", "Count"),
        AttrHelp("Which of the NPCs from the settings of NPC Control appear with it, and how many of each.")),
    field(weight, AttrHelp("How likely this formation is, compared to the others. With 2, it is twice as likely as with 1.")));
REFL_AUTO(type(Location), field(system, AttrPick(GameList::Systems), AttrHelp("The system.")),
    field(position, AttrHelp("Where it is in the system, in metres from the middle. y is the height.")));
REFL_AUTO(type(Family), field(name, AttrHelp("Any name, which only helps to find this in the list.")), field(formations, AttrHelp("What can appear.")),
    field(locations, AttrHelp("Where it can appear. Each place is only used once.")),
    field(chance, AttrMin {0}, AttrMax {100}, AttrHelp("How likely it is that anything of this appears, in percent. With 0 it never does.")),
    field(count, AttrHelp("How many formations appear.")));
REFL_AUTO(type(Config),
    field(families, AttrHelp("Formations of solars with NPCs that appear in random places when the first player logs in after the start of the server.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Startup Solars");
	pi->shortName("startup_solars");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__Login, &Login);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
