#include "MiningControl.h"

#include <FLHook/Hooks/PatchList.hpp>

namespace Plugins::MiningControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads how much was left in the zones before the last restart. */
	static void ReadStats()
	{
		const auto miningStats = Serializer::JsonToObject<MiningStats>();
		for (const auto& stats : miningStats.Stats)
		{
			const auto zone = global->zones.find(CreateID(stats.Zone.c_str()));
			if (zone == global->zones.end())
				continue;

			zone->second.currentReserve = std::min(stats.CurrentReserve, zone->second.maximumReserve);
			zone->second.mined = stats.Mined;
		}
	}

	/** @brief Fills up the zones a little, and writes to a file how much is left in them. Is called regularly. */
	void UpdateStatsFile()
	{
		MiningStats stats;
		for (auto& [_, zoneBonus] : global->zones)
		{
			zoneBonus.currentReserve += zoneBonus.rechargeRate;
			zoneBonus.currentReserve = std::min(zoneBonus.currentReserve, zoneBonus.maximumReserve);

			if (zoneBonus.zone.empty())
				continue;

			ZoneStats zs;
			zs.CurrentReserve = zoneBonus.currentReserve;
			zs.Mined = zoneBonus.mined;
			zs.Zone = zoneBonus.zone;
			stats.Stats.emplace_back(zs);
		}
		Serializer::SaveToJson(stats);
	}

	/** @brief Reads the settings, after the server has started. */
	void LoadSettingsAfterStartup()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->zones.clear();
		global->playerBonuses.clear();

		const bool debug = global->config.debugLevel;
		if (debug)
			Console::ConInfo(std::format("generic_factor={:.2f} debug={}", global->config.multiplier, global->config.debugLevel));

		// Archetype::GetEquipment and the similar functions write a warning into flserver-errors.log for every ID that does not exist. Not while this checks
		// the settings.
		std::optional<PatchList> noWarnings {std::in_place};
		for (const DWORD address : {0x9327E, 0x9944E, 0x9123E})
			noWarnings->Write(COMMON_ADDR(address), {0x90, 0x90});

		for (auto bonus : global->config.playerBonuses)
		{
			if (!ReadPlayerBonus(bonus))
				continue;

			global->playerBonuses.push_back(bonus);
			if (debug)
				Console::ConInfo(std::format("mining player bonus LootId: {} Bonus: {:.2f} Rep: {}", bonus.lootId, bonus.multiplier, bonus.faction));
		}
		noWarnings.reset();

		for (auto bonus : global->config.zoneBonuses)
		{
			if (!ReadZoneBonus(bonus))
				continue;

			global->zones[CreateID(bonus.zone.c_str())] = bonus;
			if (debug)
				Console::ConInfo(std::format("zone bonus {} Bonus={:5f} ReplacementLootId={}({}) RechargeRate={:.2f} MaxReserve={:.2f}",
				    bonus.zone,
				    bonus.multiplier,
				    bonus.replacementLoot,
				    bonus.replacementLootId,
				    bonus.rechargeRate,
				    bonus.maximumReserve));
		}
		ReadStats();

		global->Clients.clear();
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(const uint& client)
	{
		global->Clients[client] = {};
	}

	/**
	 * @brief Forgets what a player had, because they can have changed their ship while they were docked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] ShipId& ship, ClientId& client)
	{
		ClearClientInfo(client);
	}

	/**
	 * @brief The admin command "printminezones": shows all zones in which something can be mined.
	 * @param cmds Who has typed the command.
	 */
	void AdminCmd_PrintMineZones(CCmds* cmds)
	{
		Hk::ZoneUtilities::PrintZones();
		cmds->Print("OK, see the console of the server", "The zones are in the console of the server.");
	}

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"printminezones", L"", AdminCmd_PrintMineZones, L"Shows all zones in which something can be mined."),
	};

	const std::vector<Timer> timers = {{UpdateStatsFile, 60}};
} // namespace Plugins::MiningControl

using namespace Plugins::MiningControl;

REFL_AUTO(type(PlayerBonus), field(loot, AttrPick(GameList::Goods), AttrHelp("The ore that this bonus is for.")),
    field(multiplier, AttrHelp("What the amount of ore is multiplied by. Players without a bonus have 0.5.")),
    field(faction, AttrPick(GameList::Factions), AttrHelp("Only players of this faction get the bonus. If this is empty, everyone can get it.")),
    field(ships, AttrPick(GameList::Ships), AttrHelp("Only these ships get the bonus. If this is empty, all do.")),
    field(equipment, AttrPick(GameList::Equipment), AttrHelp("The ship must have all of these mounted. This can be empty.")),
    field(guns, AttrPick(GameList::Equipment), AttrHelp("The bonus is only for ore that is mined with one of these guns.")));
REFL_AUTO(type(ZoneBonus), field(zone, AttrPick(GameList::AsteroidFields), AttrHelp("The asteroid field. The command .printminezones shows what each has.")),
    field(multiplier, AttrHelp("What the amount of ore is multiplied by. Zones that are not in the list have 0.25.")),
    field(replacementLoot, AttrPick(GameList::Goods), AttrHelp("Players get this instead of what the zone usually has. This can be empty.")),
    field(maximumReserve, AttrHelp("The most ore that can be in the zone. The less is left, the less players get.")),
    field(rechargeRate, AttrHelp("How much ore is added to the zone each minute.")));
REFL_AUTO(type(ZoneStats), field(Zone), field(CurrentReserve), field(Mined))
REFL_AUTO(type(MiningStats), field(Stats))
REFL_AUTO(type(Config), field(multiplier, AttrHelp("The amount of ore is multiplied by this everywhere.")),
    field(playerBonuses, AttrHelp("How much some factions, ships or guns get.")), field(zoneBonuses, AttrHelp("How much there is in some zones.")),
    field(debugLevel, AttrMin {0}, AttrMax {2}, AttrHelp("Shows admins how the amount of ore is worked out. 0 switches it off, and 2 shows more than 1.")));

DefaultDllMainSettings(LoadSettingsAfterStartup);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Mining Control");
	pi->shortName("mining_control");
	pi->description("Changes how much players get from mining. It can depend on their ship, equipment and reputation, and fields can run out.");
	pi->settings<Config>();
	pi->timers(&timers);
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettingsAfterStartup, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__MineAsteroid, &MineAsteroid);
	pi->emplaceHook(HookedCall::IServerImpl__SPMunitionCollision, &SPMunitionCollision);
}
