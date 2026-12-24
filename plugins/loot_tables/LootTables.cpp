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
 * @paragraph configuration Configuration
 * No configuration file is needed.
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
		for (auto const& lootTable : global->config->lootTables)
		{
			// Check if the killed Ship has an Item on board, which would trigger the loot table
			if (!CheckForItem(ship, lootTable.triggerItemHashed))
			{
				// Drop nothing from this table
				continue;
			}

			// Check if the Loot Table in question applies to the destroyed ship
			if (const bool isPlayer = ship->is_player(); !((isPlayer && lootTable.applyToPlayers) || (!isPlayer && lootTable.applyToNpcs)))
			{
				// Drop nothing from this table
				continue;
			}

			// roll n times, depending on loottable
			for (uint i = 0; i < lootTable.rollCount; i++)
			{
				// Accumulate weights
				std::vector<int> weights;
				weights.reserve(lootTable.dropWeights.size());
				std::ranges::transform(lootTable.dropWeights, std::back_inserter(weights), [](const DropWeight& dw) { return dw.weighting; });

				// Choose a random index
				const auto chosenIndex = Hk::Math::RandomIndex(weights);

				// Drop item corresponding to said index
				Server.MineAsteroid(ship->iSystem,
				    ship->get_position(),
				    global->config->lootDropContainerHashed,
				    lootTable.dropWeights[chosenIndex].itemHashed,
				    lootTable.dropWeights[chosenIndex].dropCount,
				    ship->GetOwnerPlayer());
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
		config.lootDropContainerHashed = CreateID(config.lootDropContainer.c_str());

		for (auto& lootTable : config.lootTables)
		{
			lootTable.triggerItemHashed = CreateID(lootTable.triggerItem.c_str());
			for (auto& dropWeight : lootTable.dropWeights)
			{
				dropWeight.itemHashed = CreateID(dropWeight.item.c_str());
			}
		}

		global->config = std::make_unique<Config>(std::move(config));
	}
} // namespace Plugins::LootTables

using namespace Plugins::LootTables;

REFL_AUTO(type(DropWeight), field(weighting, AttrHelp("How likely this is, compared to the others in the table.")),
    field(item, AttrPick(GameList::Goods), AttrHelp("What is dropped. If this is empty, nothing is.")),
    field(dropCount, AttrHelp("How many of it are dropped.")));
REFL_AUTO(type(LootTable), field(rollCount, AttrHelp("How often something is picked from the table.")),
    field(applyToPlayers, AttrHelp("Whether players drop this.")), field(applyToNpcs, AttrHelp("Whether NPCs drop this.")),
    field(triggerItem, AttrPick(GameList::Goods), AttrHelp("Only ships with this on board drop something.")),
    field(dropWeights, AttrHelp("What can be dropped, and how likely it is.")));
REFL_AUTO(type(Config), field(lootDropContainer, AttrPick(GameList::Equipment), AttrHelp("The container that floats in space with the loot.")),
    field(lootTables, AttrHelp("What destroyed ships drop in addition to the loot of the game.")));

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
