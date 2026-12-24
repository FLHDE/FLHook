#include "RepairGuns.h"

namespace Plugins::RepairGuns
{
	const auto global = std::make_unique<Global>();

	/** @brief Reads the settings. The guns are only known after the server has started. */
	void LoadSettingsAfterStartup()
	{
		const auto config = Serializer::JsonToObject<Config>();

		global->repairs.clear();
		for (const auto& [gun, repair] : config.guns)
		{
			auto* equipment = Archetype::GetEquipment(CreateID(gun.c_str()));
			if (!equipment || equipment->get_class_type() != Archetype::GUN)
			{
				Console::ConErr(std::format("{} is not a gun", gun));
				continue;
			}
			global->repairs[static_cast<const Archetype::Gun*>(equipment)->iProjectileArchId] = repair;
		}
	}

	/**
	 * @brief Called when a shot of a player hits something. The server never gets to know about hits of repair guns.
	 * @param hit What was hit, and with which ammo.
	 * @param client The player.
	 */
	void SPMunitionCollision(const SSPMunitionCollisionInfo& hit, [[maybe_unused]] ClientId& client)
	{
		const auto repair = global->repairs.find(hit.iProjectileArchId);
		if (repair == global->repairs.end())
			return;

		global->returnCode = ReturnCode::SkipAll;

		const uint target = hit.dwTargetShip;
		float health = 0;
		float maximum = 0;
		if (!target || pub::SpaceObj::GetHealth(target, health, maximum) != 0 || health <= 0 || health >= maximum)
			return;

		pub::SpaceObj::SetRelativeHealth(target, std::min((health + repair->second) / maximum, 1.0f));
	}
} // namespace Plugins::RepairGuns

using namespace Plugins::RepairGuns;

REFL_AUTO(type(Config),
    field(guns, AttrPick(GameList::Equipment), AttrColumns("Gun", "Repair"),
        AttrHelp("How many hull points these guns repair with each hit. They do no damage anymore. The guns have to exist in the game, and "
                 "missiles don't work.")));

DefaultDllMainSettings(LoadSettingsAfterStartup);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Repair Guns");
	pi->shortName("repair_guns");
	pi->description("Lets some guns repair the ships and stations that they hit, instead of damaging them.");
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettingsAfterStartup, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__SPMunitionCollision, &SPMunitionCollision);
}
