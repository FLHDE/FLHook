/**
 * @date Feb, 2010
 * @author Cannon (Ported by Raikkonen)
 * @defgroup MiningControl Mining Control
 * @brief
 * Adds bonuses to mining.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * There are no players commands in this plugin.
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - printminezones - Lists all zones of the game with something to mine in the console of the server.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "GenericFactor": 1.0,
 *     "PlayerBonus": [
 *         {
 *             "Ammo": [
 *                 "missile01_mark01"
 *             ],
 *             "Bonus": 0.0,
 *             "Items": [
 *                 "ge_s_battery_01"
 *             ],
 *             "Loot": "commodity_gold",
 *             "Rep": "",
 *             "Ships": [
 *                 "ge_fighter"
 *             ]
 *         }
 *     ],
 *     "PluginDebug": 0,
 *     "ZoneBonus": [
 *         {
 *             "Bonus": 0.0,
 *             "CurrentReserve": 100000.0,
 *             "MaxReserve": 100000.0,
 *             "Mined": 0.0,
 *             "RechargeRate": 50.0,
 *             "ReplacementLoot": "commodity_gold",
 *             "Zone": "ExampleZone"
 *         }
 *     ]
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */
#include "MiningControl.h"

namespace Plugins::MiningControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup MiningControl
	 * @brief Return true if the cargo list contains the specified good.
	 */
	static bool ContainsEquipment(const std::list<CARGO_INFO>& cargoList, uint archId)
	{
		return std::ranges::any_of(cargoList, [archId](const CARGO_INFO& c) { return c.bMounted && c.iArchId == archId; });
	}

	/** @ingroup MiningControl
	 * @brief Return true if the player has the reputation, the ship and the equipment that a bonus needs.
	 */
	static bool CanGetBonus(const PlayerBonus& bonus, uint reputation, uint shipId, const std::list<CARGO_INFO>& cargoList)
	{
		return (bonus.Rep.empty() || bonus.RepId == reputation) && std::ranges::find(bonus.ShipIds, shipId) != bonus.ShipIds.end() &&
		    std::ranges::all_of(bonus.ItemIds, [&cargoList](uint item) { return ContainsEquipment(cargoList, item); });
	}

	/** @ingroup MiningControl
	 * @brief Find out which bonuses a player can get, if this has not been done since they left the base.
	 */
	static void CheckClientSetup(ClientId client)
	{
		auto& data = global->Clients[client];
		if (data.Setup)
			return;
		data.Setup = true;

		const auto shipId = Hk::Player::GetShipID(client);
		int remainingHoldSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, remainingHoldSize);
		if (shipId.has_error() || cargo.has_error())
			return;

		uint reputation = UINT_MAX;
		if (const auto shipObj = Hk::Client::GetInspect(client); shipObj.has_value())
			shipObj.value()->get_affiliation(reputation);

		if (global->config->PluginDebug > 1)
		{
			Console::ConInfo(std::format("client={} reputation={} shipId={} cargo:", client, reputation, shipId.value()));
			for (const auto& item : cargo.value())
				Console::ConInfo(std::to_string(item.iArchId));
		}

		for (const auto& bonus : global->PlayerBonus)
		{
			if (!CanGetBonus(bonus, reputation, shipId.value(), cargo.value()))
				continue;

			data.Bonuses.push_back(bonus);
			if (global->config->PluginDebug > 1)
				Console::ConInfo(std::format("client={} LootId={} Bonus={}", client, bonus.LootId, bonus.Bonus));
		}

		if (Hk::Admin::GetAdmin(client).has_value())
			data.Debug = global->config->PluginDebug;
	}

	/** @ingroup MiningControl
	 * @brief Return the state of a field. Fields without configuration get the default values. They have no name, so they are not saved.
	 */
	static ZoneBonus& GetField(uint zoneId)
	{
		const auto [field, isNew] = global->ZoneBonus.try_emplace(zoneId);
		if (isNew)
			field->second.Zone.clear();
		return field->second;
	}

	/** @ingroup MiningControl
	 * @brief Timer hook to update mining stats to file
	 */
	void UpdateStatsFile()
	{
		MiningStats stats;
		// Recharge the fields
		for (auto& [_, zoneBonus] : global->ZoneBonus)
		{
			zoneBonus.CurrentReserve += zoneBonus.RechargeRate;
			zoneBonus.CurrentReserve = std::min(zoneBonus.CurrentReserve, zoneBonus.MaxReserve);

			if (zoneBonus.Zone.empty())
				continue;

			ZoneStats zs;
			zs.CurrentReserve = zoneBonus.CurrentReserve;
			zs.Mined = zoneBonus.Mined;
			zs.Zone = zoneBonus.Zone;
			stats.Stats.emplace_back(zs);
		}
		Serializer::SaveToJson(stats);
	}

	const std::vector<Timer> timers = {{UpdateStatsFile, 60}};

	/** @ingroup MiningControl
	 * @brief Clear client info when a client connects.
	 */
	void ClearClientInfo(const uint& client)
	{
		global->Clients[client] = {};
	}

	/** @ingroup MiningControl
	 * @brief Archetype::GetEquipment and the similar functions write a warning into flserver-errors.log for every ID that does not exist. Switch that off
	 * while we check the configuration.
	 */
	static void ShowArchetypeWarnings(bool show)
	{
		std::array<unsigned char, 2> code = {0x90, 0x90};
		if (show)
			code = {0xFF, 0x12};

		for (const uint address : {0x62F327E, 0x62F944E, 0x62F123E})
			WriteProcMem(reinterpret_cast<char*>(address), code.data(), code.size());
	}

	/** @ingroup MiningControl
	 * @brief Return the ID of the ammo of a gun, or 0 if it is not a gun.
	 */
	static uint GetAmmoId(const std::string& nickname)
	{
		auto* equipment = Archetype::GetEquipment(CreateID(nickname.c_str()));
		if (!equipment || equipment->get_class_type() != Archetype::GUN)
			return 0;

		// These two values mean that the game has not set the ammo
		const uint ammo = static_cast<const Archetype::Gun*>(equipment)->iProjectileArchId;
		return ammo == 0xBAADF00D || ammo == 0x3E07E70 ? 0 : ammo;
	}

	/** @ingroup MiningControl
	 * @brief Return true if this is something that can be on a ship but is not a gun.
	 */
	static bool IsItem(uint id)
	{
		if (auto* equipment = Archetype::GetEquipment(id))
			return equipment->get_class_type() != Archetype::GUN;
		return Archetype::GetSimple(id) != nullptr;
	}

	/** @ingroup MiningControl
	 * @brief Look up the IDs for the names in a bonus for players. Return false if the bonus cannot be used.
	 */
	static bool ReadPlayerBonus(PlayerBonus& bonus)
	{
		bonus.LootId = CreateID(bonus.Loot.c_str());
		if (!Archetype::GetEquipment(bonus.LootId) && !Archetype::GetSimple(bonus.LootId))
		{
			Console::ConErr(std::format("Item '{}' not valid", bonus.Loot));
			return false;
		}

		if (bonus.Bonus <= 0.0f)
		{
			Console::ConErr(std::format("{}:{:5f}: bonus not valid", bonus.Loot, bonus.Bonus));
			return false;
		}

		if (!bonus.Rep.empty())
		{
			pub::Reputation::GetReputationGroup(bonus.RepId, bonus.Rep.c_str());
			if (bonus.RepId == UINT_MAX)
			{
				Console::ConErr(std::format("{}: reputation not valid", bonus.Rep));
				return false;
			}
		}

		for (const auto& ship : bonus.Ships)
		{
			if (const uint id = CreateID(ship.c_str()); Archetype::GetShip(id))
				bonus.ShipIds.push_back(id);
			else
				Console::ConErr(std::format("{}: ship not valid", ship));
		}

		for (const auto& item : bonus.Items)
		{
			if (const uint id = CreateID(item.c_str()); IsItem(id))
				bonus.ItemIds.push_back(id);
			else
				Console::ConErr(std::format("{}: item not valid", item));
		}

		for (const auto& gun : bonus.Ammo)
		{
			if (const uint id = GetAmmoId(gun))
				bonus.AmmoIds.push_back(id);
			else
				Console::ConErr(std::format("{}: ammo not valid", gun));
		}
		return true;
	}

	/** @ingroup MiningControl
	 * @brief Check a bonus for a zone and replace values that make no sense. Return false if the bonus cannot be used.
	 */
	static bool ReadZoneBonus(ZoneBonus& bonus)
	{
		if (bonus.Zone.empty())
		{
			Console::ConErr("Zone without name");
			return false;
		}

		if (bonus.Bonus <= 0.0f)
		{
			Console::ConErr(std::format("{}:{:.2f}: bonus not valid", bonus.Zone, bonus.Bonus));
			return false;
		}

		if (!bonus.ReplacementLoot.empty())
			bonus.ReplacementLootId = CreateID(bonus.ReplacementLoot.c_str());
		if (bonus.RechargeRate <= 0.0f)
			bonus.RechargeRate = 50;
		if (bonus.MaxReserve <= 0.0f)
			bonus.MaxReserve = 100000;
		bonus.CurrentReserve = std::min(bonus.CurrentReserve, bonus.MaxReserve);
		return true;
	}

	/** @ingroup MiningControl
	 * @brief Restore how much was left in the zones before the last restart.
	 */
	static void ReadStats()
	{
		const auto miningStats = Serializer::JsonToObject<MiningStats>();
		for (const auto& stats : miningStats.Stats)
		{
			const auto zone = global->ZoneBonus.find(CreateID(stats.Zone.c_str()));
			if (zone == global->ZoneBonus.end())
				continue;

			zone->second.CurrentReserve = std::min(stats.CurrentReserve, zone->second.MaxReserve);
			zone->second.Mined = stats.Mined;
		}
	}

	/** @ingroup MiningControl
	 * @brief Load the configuration
	 */
	void LoadSettingsAfterStartup()
	{
		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());
		global->ZoneBonus.clear();
		global->PlayerBonus.clear();

		const bool debug = global->config->PluginDebug;
		if (debug)
			Console::ConInfo(std::format("generic_factor={:.2f} debug={}", global->config->GenericFactor, global->config->PluginDebug));

		ShowArchetypeWarnings(false);
		for (auto bonus : global->config->PlayerBonus)
		{
			if (!ReadPlayerBonus(bonus))
				continue;

			global->PlayerBonus.push_back(bonus);
			if (debug)
				Console::ConInfo(std::format("mining player bonus LootId: {} Bonus: {:.2f} Rep: {}", bonus.LootId, bonus.Bonus, bonus.Rep));
		}
		ShowArchetypeWarnings(true);

		for (auto bonus : global->config->ZoneBonus)
		{
			if (!ReadZoneBonus(bonus))
				continue;

			global->ZoneBonus[CreateID(bonus.Zone.c_str())] = bonus;
			if (debug)
				Console::ConInfo(std::format("zone bonus {} Bonus={:5f} ReplacementLootId={}({}) RechargeRate={:.2f} MaxReserve={:.2f}",
				    bonus.Zone,
				    bonus.Bonus,
				    bonus.ReplacementLoot,
				    bonus.ReplacementLootId,
				    bonus.RechargeRate,
				    bonus.MaxReserve));
		}
		ReadStats();

		// The bonuses of the players may have changed
		global->Clients.clear();
	}

	/** @ingroup MiningControl
	 * @brief PlayerLaunch hook. Calls ClearClientInfo.
	 */
	void PlayerLaunch([[maybe_unused]] ShipId& ship, ClientId& client)
	{
		ClearClientInfo(client);
	}

	/** @ingroup MiningControl
	 * @brief Return the zone with the asteroids around a position, or nullptr if there is nothing to mine.
	 */
	static const Universe::IZone* GetMineableZone(SystemId system, const Vector& position)
	{
		CmnAsteroid::CAsteroidSystem* asteroids = CmnAsteroid::Find(system);
		if (!asteroids)
			return nullptr;

		for (auto* field = asteroids->FindFirst(); field; field = asteroids->FindNext())
		{
			const Universe::IZone* zone = field->get_lootable_zone(position);
			if (field->near_field(position) && zone && zone->lootableZone)
				return zone;
		}
		return nullptr;
	}

	/** @ingroup MiningControl
	 * @brief Return the bonus of a player for a commodity and the ammo of the gun they use, or nullptr if they get none.
	 */
	static const PlayerBonus* GetPlayerBonus(ClientId client, uint lootId, uint ammoId)
	{
		const auto& data = global->Clients[client];
		bool isRightShip = false;
		for (const auto& bonus : data.Bonuses)
		{
			if (bonus.LootId != lootId)
				continue;

			if (std::ranges::find(bonus.AmmoIds, ammoId) != bonus.AmmoIds.end())
				return &bonus;
			isRightShip = true;
		}

		if (data.Debug)
			PrintUserCmdText(client, isRightShip ? L"* Wrong gun" : L"* Wrong ship/equip/rep");
		return nullptr;
	}

	/** @ingroup MiningControl
	 * @brief Return who gets the ore: the player that the miner has targeted if they are near, otherwise the miner.
	 */
	static ClientId GetReceiver(ClientId client, ShipId ship)
	{
		const auto target = Hk::Player::GetTargetClientID(client);
		if (target.has_error())
			return client;

		const auto distance = Hk::Math::Distance3DByShip(ship, ClientInfo[target.value()].ship);
		return distance.has_value() && distance.value() < 1000.0f ? target.value() : client;
	}

	/** @ingroup MiningControl
	 * @brief Write to the log if a player mines faster than it should be possible.
	 */
	static void CheckMiningRate(ClientId client, const Vector& position, const Universe::IZone& zone)
	{
		auto& data = global->Clients[client];
		data.MineAsteroidEvents++;

		const time_t now = time(nullptr);
		if (data.MineAsteroidSampleStart >= now)
			return;

		if (const float average = static_cast<float>(data.MineAsteroidEvents) / 30.0f; average > 2.0f)
		{
			const std::wstring charName = ToWChar(Players.GetActiveCharacterName(client));
			AddLog(LogType::Normal,
			    LogLevel::Info,
			    std::format("High mining rate charname={} rate={:.1f}/sec location={:.1f},{:.1f},{:.1f} system={} zone={}",
			        wstos(charName),
			        average,
			        position.x,
			        position.y,
			        position.z,
			        zone.systemId,
			        zone.iZoneId));
		}

		data.MineAsteroidSampleStart = now + 30;
		data.MineAsteroidEvents = 0;
	}

	/** @ingroup MiningControl
	 * @brief Put the ore into the hold of the receiver, as far as there is space.
	 */
	static void GiveLoot(ClientId client, ClientId receiver, uint lootId, int count)
	{
		float freeSpace = 0;
		pub::Player::GetRemainingHoldSize(receiver, freeSpace);
		count = std::min(count, static_cast<int>(freeSpace));
		if (count > 0)
			Hk::Player::AddCargo(receiver, lootId, count, false);
		else
			pub::Player::SendNNMessage(client, CreateID("insufficient_cargo_space"));
	}

	/** @ingroup MiningControl
	 * @brief Work out how much a player gets for a hit, and take it out of the zone.
	 */
	static void Mine(ClientId client, ShipId ship, const Vector& position, const Universe::IZone& zone, uint ammoId)
	{
		auto& data = global->Clients[client];

		// If something else than a rock that can be mined is shot, we do not have a mining event
		if (data.PendingMineAsteroidEvents == 0)
			return;
		data.PendingMineAsteroidEvents--;

		ZoneBonus& field = GetField(zone.iZoneId);
		const uint lootId = field.ReplacementLootId ? field.ReplacementLootId : zone.lootableZone->dynamic_loot_commodity;
		const auto* bonus = GetPlayerBonus(client, lootId, ammoId);

		// The emptier the field, the less there is to find
		const float zoneBonus = (field.Bonus != 0.0f ? field.Bonus : 0.25f) * (field.CurrentReserve / field.MaxReserve);
		const float playerBonus = bonus ? bonus->Bonus : 0.5f;
		const float random = Hk::Math::RandomFloat(0, 1);
		auto lootCount =
		    static_cast<int>(random * global->config->GenericFactor * zoneBonus * playerBonus * static_cast<float>(zone.lootableZone->dynamic_loot_count2));

		field.CurrentReserve -= static_cast<float>(lootCount);
		field.Mined += static_cast<float>(lootCount);
		if (field.CurrentReserve <= 0)
		{
			field.CurrentReserve = 0;
			lootCount = 0;
		}

		if (data.Debug)
		{
			PrintUserCmdText(client,
			    std::format(L"* fRand={} fGenericBonus={} fPlayerBonus={} fZoneBonus={} iLootCount={} LootId={}/{} CurrentReserve={:.1f}",
			        random,
			        global->config->GenericFactor,
			        playerBonus,
			        zoneBonus,
			        lootCount,
			        lootId,
			        zone.lootableZone->dynamic_loot_container,
			        field.CurrentReserve));
		}

		CheckMiningRate(client, position, zone);

		if (lootCount)
			GiveLoot(client, bonus ? GetReceiver(client, ship) : client, lootId, lootCount);
	}

	/** @ingroup MiningControl
	 * @brief Called when a gun hits something.
	 */
	void SPMunitionCollision(struct SSPMunitionCollisionInfo const& ci, ClientId& client)
	{
		// If this is not a lootable rock, do no other processing.
		if (ci.dwTargetShip != 0)
			return;

		global->returnCode = ReturnCode::SkipAll;

		CheckClientSetup(client);

		const auto ship = Hk::Player::GetShip(client);
		const auto system = Hk::Player::GetSystem(client);
		if (ship.has_error() || system.has_error())
			return;

		const auto [position, _] = Hk::Solar::GetLocation(ship.value(), IdType::Ship).value();
		if (const auto* zone = GetMineableZone(system.value(), position))
			Mine(client, ship.value(), position, *zone, ci.iProjectileArchId);
	}

	/** @ingroup MiningControl
	 * @brief Called when an asteroid is mined. We ignore all of the parameters from the client, but the next hits of the player give something.
	 */
	void MineAsteroid([[maybe_unused]] SystemId& clientSystemId, [[maybe_unused]] const class Vector& vPos, [[maybe_unused]] const uint& crateId,
	    [[maybe_unused]] const uint& lootId, [[maybe_unused]] const uint& count, ClientId& client)
	{
		global->returnCode = ReturnCode::SkipAll;
		global->Clients[client].PendingMineAsteroidEvents += 4;
	}

	/** @ingroup MiningControl
	 * @brief Is called when an admin types ".printminezones".
	 */
	void AdminCmd_PrintMineZones(CCmds* cmds)
	{
		Hk::ZoneUtilities::PrintZones();
		cmds->Print("OK, see the console of the server");
	}

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"printminezones", L"", AdminCmd_PrintMineZones, L"Shows all zones in which something can be mined."),
	};
} // namespace Plugins::MiningControl

using namespace Plugins::MiningControl;

REFL_AUTO(type(PlayerBonus), field(Loot, AttrPick(GameList::Goods), AttrHelp("The ore that this bonus is for.")),
    field(Bonus, AttrHelp("What the amount of ore is multiplied by.")),
    field(Rep, AttrPick(GameList::Factions), AttrHelp("Only players of this faction get the bonus. If this is empty, everyone can get it.")),
    field(Ships, AttrPick(GameList::Ships), AttrHelp("Only these ships get the bonus.")),
    field(Items, AttrPick(GameList::Equipment), AttrHelp("The ship must have all of these mounted.")),
    field(Ammo, AttrPick(GameList::Equipment), AttrHelp("The ammo of the mining guns.")));
REFL_AUTO(type(ZoneBonus), field(Zone, AttrHelp("The nickname of the zone.")), field(Bonus, AttrHelp("What the amount of ore is multiplied by.")),
    field(ReplacementLoot, AttrPick(GameList::Goods), AttrHelp("Players get this instead of what the zone usually has.")),
    field(RechargeRate, AttrHelp("How much ore is added to the zone each minute.")),
    field(CurrentReserve, AttrHelp("How much ore is in the zone now. The less there is, the harder it is to mine.")),
    field(MaxReserve, AttrHelp("The most ore that can be in the zone.")), field(Mined, AttrHelp("How much ore has been mined.")));
REFL_AUTO(type(ZoneStats), field(Zone), field(CurrentReserve), field(Mined))
REFL_AUTO(type(MiningStats), field(Stats))
REFL_AUTO(type(Config), field(PlayerBonus, AttrHelp("More ore for some factions, ships or equipment.")), field(ZoneBonus, AttrHelp("More ore in some zones.")),
    field(GenericFactor, AttrHelp("The amount of ore is multiplied by this everywhere.")),
    field(PluginDebug, AttrHelp("Shows in the console how the amount of ore is worked out. 0 switches it off, and 2 shows more than 1.")));

DefaultDllMainSettings(LoadSettingsAfterStartup);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Mining Control");
	pi->shortName("mining_control");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->timers(&timers);
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettingsAfterStartup, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__MineAsteroid, &MineAsteroid);
	pi->emplaceHook(HookedCall::IServerImpl__SPMunitionCollision, &SPMunitionCollision);
}
