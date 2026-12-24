/**
 * @date 23/07/2023
 * @author Shiniri
 * @defgroup LootTables Loot Tables
 * @brief
 * This plugin implements functionality which allows for more control over what items get
 * dropped when a ship is destroyed, and over their drop probabilities.
 *
 * @paragraph cmds Player Commands
 * There are no cmds player commands in this plugin.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin depends on <random>
 */

// Includes
#include "LootTables.hpp"

namespace Plugins::LootTables
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup LootTables
	 * @brief Checks if a certain item is on board a ship. (Potentially replaced in future)
	 * For now this also only works for commodities!
	 */
	bool CheckForItem(CShip* ship, const uint triggerItemHashed)
	{
		CEquipTraverser traverser(UINT_MAX);
		CEquip const* equip = GetEquipManager(ship)->Traverse(traverser);
		while (equip)
		{
			EquipDesc equipDesc;
			equip->GetEquipDesc(equipDesc);

			if (equipDesc.iArchId == triggerItemHashed)
			{
				return true;
			}

			equip = GetEquipManager(ship)->Traverse(traverser);
		}
		return false;
	}

	/** @ingroup LootTables
	 * @brief Hook on ShipDestroyed. Applies loot table if possible, drops one of the items from the table at random.
	 */
	void ShipDestroyed([[maybe_unused]] DamageList** dmgList, const DWORD** ecx, [[maybe_unused]] const uint& kill)
	{
		// Get cShip from NPC?
		CShip* ship = Hk::Player::CShipFromShipDestroyed(ecx);
		for (const auto& table : global->config->tables)
		{
			if (!(ship->is_player() ? table.fromPlayers : table.fromNpcs) || table.drops.empty())
				continue;
			if (!table.triggerItem.empty() && !CheckForItem(ship, table.triggerItemId))
				continue;

			std::vector<int> weights;
			std::ranges::transform(table.drops, std::back_inserter(weights), &Drop::weight);
			for (uint i = 0; i < table.rolls; i++)
			{
				if (const auto& drop = table.drops[Hk::Math::RandomIndex(weights)]; !drop.item.empty())
					Server.MineAsteroid(ship->iSystem, ship->get_position(), global->container, drop.itemId, drop.count, ship->GetOwnerPlayer());
			}
		}
	}

	/** @ingroup KillTracker
	 * @brief LoadSettings hook. Loads/generates config file
	 */
	void LoadSettings()
	{
		// Load JSON config
		auto config = Serializer::JsonToObject<Config>();

		// Hash nicknames
		global->container = CreateID(config.container.c_str());
		for (auto& table : config.tables)
		{
			table.triggerItemId = CreateID(table.triggerItem.c_str());
			for (auto& drop : table.drops)
				drop.itemId = CreateID(drop.item.c_str());
		}

		global->config = std::make_unique<Config>(std::move(config));
	}
} // namespace Plugins::LootTables

using namespace Plugins::LootTables;

REFL_AUTO(type(Drop), field(item, AttrPick(GameList::Goods), AttrHelp("What is dropped. If this is empty, nothing is.")),
    field(count, AttrHelp("How many of it are dropped.")),
    field(weight, AttrHelp("How likely this is, compared to the others in the table. With 2, it is twice as likely as with 1.")));
REFL_AUTO(type(LootTable), field(triggerItem, AttrPick(GameList::Goods), AttrHelp("Only ships with this on board drop something. If this is empty, all do.")),
    field(fromPlayers, AttrHelp("Whether players drop this.")), field(fromNpcs, AttrHelp("Whether NPCs drop this.")),
    field(rolls, AttrHelp("How often something is picked from the table.")), field(drops, AttrHelp("What can be dropped, and how likely it is.")));
REFL_AUTO(type(Config), field(container, AttrPick(GameList::Equipment), AttrHelp("The container that floats in space with the loot.")),
    field(tables, AttrHelp("What destroyed ships drop in addition to the loot of the game.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Loot Tables");
	pi->shortName("loot_tables");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
}
