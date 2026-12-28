#include "StartupSolars.hpp"

namespace Plugins::StartupSolars
{
	const auto global = std::make_unique<Global>();

	/**
	 * @brief Picks one of the formations by their weights.
	 * @param family The formations.
	 * @return The formation.
	 */
	static const Formation& ChooseFormation(const Family& family)
	{
		std::vector<int> weights;
		std::ranges::transform(family.formations, std::back_inserter(weights), &Formation::weight);
		return family.formations[Hk::Math::RandomIndex(weights)];
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief Finds the plugins that create NPCs and solars. This is called when the server has started, because all plugins are loaded then.
	 * @param info What the server was started with.
	 */
	void Startup([[maybe_unused]] const SStartupInfo& info)
	{
		global->npcCommunicator =
		    static_cast<Plugins::NPCControl::NpcCommunicator*>(PluginCommunicator::ImportPluginCommunicator(Plugins::NPCControl::NpcCommunicator::pluginName));

		global->solarCommunicator = static_cast<Plugins::SolarControl::SolarCommunicator*>(
		    PluginCommunicator::ImportPluginCommunicator(Plugins::SolarControl::SolarCommunicator::pluginName));

		global->isFirstLogin = global->npcCommunicator && global->solarCommunicator;
		if (!global->isFirstLogin)
			Console::ConErr("Startup Solars can't create anything, because it needs the plugins Solar Control and NPC Control.");
	}

	/**
	 * @brief Creates the solars and their NPCs. The server is only ready for that when the first player logs in.
	 * @param loginInfo The account and the password of the player.
	 * @param client The player.
	 */
	void Login([[maybe_unused]] struct SLoginInfo const& loginInfo, [[maybe_unused]] const uint& client)
	{
		if (!std::exchange(global->isFirstLogin, false))
			return;

		for (const auto& family : global->config.families)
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
	}

} // namespace Plugins::StartupSolars

using namespace Plugins::StartupSolars;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->name("Startup Solars");
	info->shortName("startup_solars");
	info->description("Creates stations and other objects in space when the server starts. It can choose one of several places at random. Needs Solar Control "
	                  "and NPC Control.");
	info->settings<Config>();
	info->returnCode(&global->returnCode);
	info->emplaceHook(HookedCall::IServerImpl__Startup, &Startup, HookStep::After);
	info->emplaceHook(HookedCall::IServerImpl__Login, &Login);
	info->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
