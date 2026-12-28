#include "HullRegeneration.h"

IMPORT uint g_DmgTo;
IMPORT uint g_DmgToSpaceId;

namespace Plugins::HullRegeneration
{
	const auto global = std::make_unique<Global>();

	/**
	 * @brief Finds the speed for the ship that the player flies. The classes have these numbers in shiparch.ini.
	 * @param speed The speeds for all classes.
	 * @param client The player.
	 * @return The speed.
	 */
	static float GetSpeed(const RepairSpeed& speed, ClientId client)
	{
		const auto* ship = Archetype::GetShip(Players[client].shipArchetype);
		switch (ship ? ship->iShipClass : UINT_MAX)
		{
			case 0:
				return speed.lightFighters;
			case 1:
				return speed.heavyFighters;
			case 2:
				return speed.freighters;
			case 3:
				return speed.veryHeavyFighters;
			default:
				return speed.otherShips;
		}
	}

	/**
	 * @brief Finds out how fast the ship of a player repairs itself. This can't change in space.
	 * @param client The player.
	 */
	static void UpdatePlayer(ClientId client)
	{
		float best = 0;
		for (const auto& [item, speed] : global->config.equipment)
		{
			if (Hk::Player::HasMounted(client, CreateID(item.c_str())))
				best = std::max(best, GetSpeed(speed, client));
		}

		if (best > 0)
			global->players[client] = best;
		else
			global->players.erase(client);
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		global->objectSpeeds.clear();
		for (const auto& objects : {global->config.npcShips, global->config.stations})
		{
			for (const auto& [archetype, speed] : objects)
				global->objectSpeeds[CreateID(archetype.c_str())] = speed;
		}

		global->players.clear();
		global->damagedObjects.clear();
		for (const ClientId client : Hk::Client::GetClients())
		{
			if (Hk::Player::GetShip(client).has_value())
				UpdatePlayer(client);
		}
	}

	/**
	 * @brief Repairs some of the hull.
	 * @param object The ship or the station.
	 * @param percent How much of the hull is repaired.
	 * @return False if there is nothing more to repair, or nothing left.
	 */
	static bool Repair(uint object, float percent)
	{
		float health = 0;
		float maximum = 0;
		if (pub::SpaceObj::GetHealth(object, health, maximum) != 0 || health <= 0 || health >= maximum)
			return false;

		pub::SpaceObj::SetRelativeHealth(object, std::min(health / maximum + percent / 100, 1.0f));
		return true;
	}

	/** @brief Repairs all ships and stations a little. Is called once per second. */
	void RepairAll()
	{
		for (const auto& [client, speed] : global->players)
		{
			if (const auto ship = Hk::Player::GetShip(client); ship.has_value())
				Repair(ship.value(), speed);
		}

		std::erase_if(global->damagedObjects, [](const auto& object) { return !Repair(object.first, object.second); });
	}

	const std::vector<Timer> timers = {{RepairAll, 1}};

	/**
	 * @brief Called when something is damaged. Remembers the NPCs and stations that have to be repaired, so that the timer does not have to look for them.
	 * @param damageList The damage.
	 * @param subObjId The part that was hit.
	 * @param newHitPoints What is left of it.
	 * @param fate Whether this part breaks off or explodes.
	 */
	void AddDamageEntry([[maybe_unused]] const DamageList* const& damageList, const ushort& subObjId, const float& newHitPoints,
	    [[maybe_unused]] const DamageEntry::SubObjFate& fate)
	{
		constexpr ushort HULL = 1;
		if (g_DmgTo || subObjId != HULL || newHitPoints <= 0 || global->objectSpeeds.empty())
			return;

		// This function has solar in its name, but it is for ships as well
		uint archetype = 0;
		pub::SpaceObj::GetSolarArchetypeID(g_DmgToSpaceId, archetype);
		if (const auto speed = global->objectSpeeds.find(archetype); speed != global->objectSpeeds.end())
			global->damagedObjects[g_DmgToSpaceId] = speed->second;
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		UpdatePlayer(client);
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->players.erase(client);
	}
} // namespace Plugins::HullRegeneration

using namespace Plugins::HullRegeneration;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Hull Regeneration");
	pi->shortName("hull_regeneration");
	pi->description("Slowly repairs the hull of ships that have some equipment, and of the NPCs and stations that you choose.");
	pi->settings<Config>();
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__AddDamageEntry, &AddDamageEntry, HookStep::After);
}
