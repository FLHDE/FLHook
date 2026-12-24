/**
 * @date Dec, 2026
 * @author Based on RepairGun by ||KOS||Acid
 * @defgroup RepairGuns Repair Guns
 * @brief
 * The Repair Guns plugin lets some guns repair the ships and stations that they hit, instead of damaging them.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "RepairGuns.h"

namespace Plugins::RepairGuns
{
	const auto global = std::make_unique<Global>();

	/** @ingroup RepairGuns
	 * @brief Loads the settings. The guns are only known after the server has started.
	 */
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

	/** @ingroup RepairGuns
	 * @brief Hook on SPMunitionCollision, when a shot of a player hits something. The server never gets to know about hits of repair guns, so they do no
	 * damage, and nobody gets angry about them.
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

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::RepairGuns;

REFL_AUTO(type(Config),
    field(guns, AttrPick(GameList::Equipment), AttrColumns("Gun", "Repair"),
        AttrHelp("How many hull points these guns repair with each hit. They do no damage anymore. The guns have to exist in the game, and "
                 "missiles don't work.")));

DefaultDllMainSettings(LoadSettingsAfterStartup);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Repair Guns");
	pi->shortName("repair_guns");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettingsAfterStartup, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__SPMunitionCollision, &SPMunitionCollision);
}
