#include "LootTables.hpp"

namespace Plugins::LootTables
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Checks whether an item is on board of a ship. For now, this only works for cargo and for equipment that is not mounted.
	 * @param ship The ship.
	 * @param triggerItemHashed The item.
	 * @return True if that is the case.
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

	/**
	 * @brief Called when a ship was destroyed. Drops one of the items from each table that fits.
	 * @param damageList The damage that has destroyed the ship.
	 * @param inspect The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed([[maybe_unused]] DamageList** damageList, const DWORD** inspect, [[maybe_unused]] const uint& kill)
	{
		CShip* ship = Hk::Player::CShipFromShipDestroyed(inspect);
		for (const auto& table : global->config.tables)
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

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		auto& config = global->config;

		global->container = CreateID(config.container.c_str());
		for (auto& table : config.tables)
		{
			table.triggerItemId = CreateID(table.triggerItem.c_str());
			for (auto& drop : table.drops)
				drop.itemId = CreateID(drop.item.c_str());
		}
	}
} // namespace Plugins::LootTables

using namespace Plugins::LootTables;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Loot Tables");
	info->SetShortName("loot_tables");
	info->SetDescription("Decides what destroyed ships leave behind, and how likely each item is.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
}
