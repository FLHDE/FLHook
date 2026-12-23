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
 * - printminezones - Prints all the configured mining zones.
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
			if (zoneBonus.CurrentReserve > zoneBonus.MaxReserve)
				zoneBonus.CurrentReserve = zoneBonus.MaxReserve;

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
	 * @brief Load the configuration
	 */
	void LoadSettingsAfterStartup()
	{
		global->ZoneBonus.clear();
		global->PlayerBonus.clear();

		// Patch Archetype::GetEquipment & Archetype::GetShip to suppress annoying
		// warnings flserver-errors.log
		unsigned char patch1[] = {0x90, 0x90};
		WriteProcMem((char*)0x62F327E, &patch1, 2);
		WriteProcMem((char*)0x62F944E, &patch1, 2);
		WriteProcMem((char*)0x62F123E, &patch1, 2);

		auto config = Serializer::JsonToObject<Config>();

		if (config.PluginDebug)
			Console::ConInfo(std::format("generic_factor={:.2f} debug={}", config.GenericFactor, config.PluginDebug));

		for (auto& pb : config.PlayerBonus)
		{
			pb.LootId = CreateID(pb.Loot.c_str());
			if (!Archetype::GetEquipment(pb.LootId) && !Archetype::GetSimple(pb.LootId))
			{
				Console::ConErr(std::format("Item '{}' not valid", pb.Loot));
				continue;
			}

			if (pb.Bonus <= 0.0f)
			{
				Console::ConErr(std::format("{}:{:5f}: bonus not valid", pb.Loot, pb.Bonus));
				continue;
			}

			pb.RepId = -1;
			if (!pb.Rep.empty())
				pub::Reputation::GetReputationGroup(pb.RepId, pb.Rep.c_str());
			if (!pb.Rep.empty() && pb.RepId == UINT_MAX)
			{
				Console::ConErr(std::format("{}: reputation not valid", pb.Rep));
				continue;
			}

			for (const auto& ship : pb.Ships)
			{
				uint ShipId = CreateID(ship.c_str());
				if (!Archetype::GetShip(ShipId))
				{
					Console::ConErr(std::format("{}: ship not valid", ship));
					continue;
				}
				pb.ShipIds.push_back(ShipId);
			}

			for (const auto& item : pb.Items)
			{
				uint ItemId = CreateID(item.c_str());
				if (auto equipment = Archetype::GetEquipment(ItemId); equipment ? equipment->get_class_type() != Archetype::GUN : Archetype::GetSimple(ItemId) != nullptr)
					pb.ItemIds.push_back(ItemId);
				else
				{
					Console::ConErr(std::format("{}: item not valid", item));
					continue;
				}
			}

			for (const auto& ammo : pb.Ammo)
			{
				uint ItemId = CreateID(ammo.c_str());
				if (auto equipment = Archetype::GetEquipment(ItemId); equipment && equipment->get_class_type() == Archetype::GUN)
				{
					const Archetype::Gun* gun = static_cast<Archetype::Gun*>(equipment);
					if (gun->iProjectileArchId && gun->iProjectileArchId != 0xBAADF00D && gun->iProjectileArchId != 0x3E07E70)
					{
						pb.AmmoIds.push_back(gun->iProjectileArchId);
						continue;
					}
				}
				Console::ConErr(std::format("{}: ammo not valid", ammo));
			}

			global->PlayerBonus.push_back(pb);

			if (config.PluginDebug)
			{
				Console::ConInfo(std::format("mining player bonus LootId: {} Bonus: {:.2f} RepId: {}\n", pb.LootId, pb.Bonus, pb.Rep));
			}
		}

		for (auto& zb : config.ZoneBonus)
		{
			if (zb.Zone.empty())
			{
				Console::ConErr(std::format("{}: zone not valid", zb.Zone));
				continue;
			}

			if (zb.Bonus <= 0.0f)
			{
				Console::ConErr(std::format("{}:{:.2f}: bonus not valid", zb.Zone, zb.Bonus));
				continue;
			}

			if (!zb.ReplacementLoot.empty())
				zb.ReplacementLootId = CreateID(zb.ReplacementLoot.c_str());

			if (zb.RechargeRate <= 0.0f)
				zb.RechargeRate = 50;

			if (zb.MaxReserve <= 0.0f)
				zb.MaxReserve = 100000;

			zb.CurrentReserve = std::min(zb.CurrentReserve, zb.MaxReserve);
			global->ZoneBonus[CreateID(zb.Zone.c_str())] = zb;

			if (config.PluginDebug)
			{
				Console::ConInfo(std::format("zone bonus {} Bonus={:5f} ReplacementLootId={}({}) RechargeRate={:.2f} MaxReserve={:.2f}\n",
				    zb.Zone,
				    zb.Bonus,
				    zb.ReplacementLoot,
				    zb.ReplacementLootId,
				    zb.RechargeRate,
				    zb.MaxReserve));
			}
		}

		for (const auto miningStats = Serializer::JsonToObject<MiningStats>(); auto& zone : miningStats.Stats)
		{
			uint ZoneId = CreateID(zone.Zone.c_str());
			if (global->ZoneBonus.contains(ZoneId))
			{
				global->ZoneBonus[ZoneId].CurrentReserve = std::min(zone.CurrentReserve, global->ZoneBonus[ZoneId].MaxReserve);
				global->ZoneBonus[ZoneId].Mined = zone.Mined;
			}
		}

		global->config = std::make_unique<Config>(config);

		// Remove patch now that we've finished loading.
		unsigned char patch2[] = {0xFF, 0x12};
		WriteProcMem((char*)0x62F327E, &patch2, 2);
		WriteProcMem((char*)0x62F944E, &patch2, 2);
		WriteProcMem((char*)0x62F123E, &patch2, 2);

		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			uint client = playerData->iOnlineId;
			ClearClientInfo(client);
		}
	}

	/** @ingroup MiningControl
	 * @brief PlayerLaunch hook. Calls ClearClientInfo.
	 */
	void PlayerLaunch([[maybe_unused]] ShipId& ship, ClientId& client)
	{
		ClearClientInfo(client);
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

		// Initialise the mining setup for this client if it hasn't been done
		// already.
		CheckClientSetup(client);

		uint ship = Hk::Player::GetShip(client).value();

		auto [shipPosition, _] = Hk::Solar::GetLocation(ship, IdType::Ship).value();

		SystemId iClientSystemId = Hk::Player::GetSystem(client).value();
		CmnAsteroid::CAsteroidSystem* csys = CmnAsteroid::Find(iClientSystemId);
		if (csys)
		{
			// Find asteroid field that matches the best.
			for (CmnAsteroid::CAsteroidField* cfield = csys->FindFirst(); cfield; cfield = csys->FindNext())
			{
				try
				{
					const Universe::IZone* zone = cfield->get_lootable_zone(shipPosition);
					if (cfield->near_field(shipPosition) && zone && zone->lootableZone)
					{
						ClientData& cd = global->Clients[client];

						// If something else than a rock that can be mined is shot, we do not have a mining event
						if (cd.PendingMineAsteroidEvents == 0)
							return;
						cd.PendingMineAsteroidEvents--;

						ZoneBonus& field = GetField(zone->iZoneId);

						// Adjust the bonus based on the zone.
						float zoneBonus = 0.25f;
						if (field.Bonus != 0.0f)
							zoneBonus = field.Bonus;

						// If the field is getting mined out, reduce the bonus
						zoneBonus *= field.CurrentReserve / field.MaxReserve;

						uint lootId = zone->lootableZone->dynamic_loot_commodity;
						uint crateId = zone->lootableZone->dynamic_loot_container;

						// Change the commodity if appropriate.
						if (field.ReplacementLootId)
							lootId = field.ReplacementLootId;

						// Look for a bonus for this commodity and this gun
						const PlayerBonus* bonus = nullptr;
						bool isRightShip = false;
						for (const auto& possible : cd.Bonuses)
						{
							if (possible.LootId != lootId)
								continue;

							isRightShip = true;
							if (std::ranges::find(possible.AmmoIds, ci.iProjectileArchId) != possible.AmmoIds.end())
							{
								bonus = &possible;
								break;
							}
						}
						if (!bonus && cd.Debug)
							PrintUserCmdText(client, isRightShip ? L"* Wrong gun" : L"* Wrong ship/equip/rep");

						// If either no mining gun was used in the shot, or the
						// character isn't using a valid mining combo for this
						// commodity, set bonus to *0.5
						const float fPlayerBonus = bonus ? bonus->Bonus : 0.5f;

						// If this ship is has another ship targetted then send the
						// ore into the cargo hold of the other ship.
						uint sendToClientId = client;
						if (bonus)
						{
							if (const auto target = Hk::Player::GetTargetClientID(client); target.has_value())
							{
								const auto distance = Hk::Math::Distance3DByShip(ship, ClientInfo[target.value()].ship);
								if (distance.has_value() && distance.value() < 1000.0f)
									sendToClientId = target.value();
							}
						}

						// Calculate the loot drop count
						const float random = Hk::Math::RandomFloat(0, 1);

						// Calculate the loot drop and drop it.
						auto lootCount = static_cast<int>(
						    random * global->config->GenericFactor * zoneBonus * fPlayerBonus * static_cast<float>(zone->lootableZone->dynamic_loot_count2));

						// Remove this lootCount from the field
						field.CurrentReserve -= static_cast<float>(lootCount);
						field.Mined += static_cast<float>(lootCount);
						if (field.CurrentReserve <= 0)
						{
							field.CurrentReserve = 0;
							lootCount = 0;
						}

						if (global->Clients[client].Debug)
						{
							PrintUserCmdText(client,
							    std::format(L"* fRand={} fGenericBonus={} fPlayerBonus={} fZoneBonus={} iLootCount={} LootId={}/{} CurrentReserve={:.1f}",
							        random,
							        global->config->GenericFactor,
							        fPlayerBonus,
							        zoneBonus,
							        lootCount,
							        lootId,
							        crateId,
							        field.CurrentReserve));
						}

						global->Clients[client].MineAsteroidEvents++;
						if (global->Clients[client].MineAsteroidSampleStart < time(0))
						{
							if (float average = static_cast<float>(global->Clients[client].MineAsteroidEvents) / 30.0f; average > 2.0f)
							{
								std::wstring CharName = (const wchar_t*)Players.GetActiveCharacterName(client);
								AddLog(LogType::Normal,
								    LogLevel::Info,
								    std::format("High mining rate charname={} rate={:.1f}/sec location={:.1f},{:.1f},{:.1f} system={} zone={}",
								        wstos(CharName),
								        average,
								        shipPosition.x,
								        shipPosition.y,
								        shipPosition.z,
								        zone->systemId,
								        zone->iZoneId));
							}

							global->Clients[client].MineAsteroidSampleStart = time(0) + 30;
							global->Clients[client].MineAsteroidEvents = 0;
						}

						if (lootCount)
						{
							float fHoldRemaining = 0;
							pub::Player::GetRemainingHoldSize(sendToClientId, fHoldRemaining);
							if (fHoldRemaining < static_cast<float>(lootCount))
							{
								lootCount = (int)fHoldRemaining;
							}
							if (lootCount == 0)
							{
								pub::Player::SendNNMessage(client, CreateID("insufficient_cargo_space"));
								return;
							}
							Hk::Player::AddCargo(sendToClientId, lootId, lootCount, false);
						}
						return;
					}
				}
				catch (...)
				{
					AddLog(LogType::Normal, LogLevel::Err, "Exception in Mining Control while mining");
				}
			}
		}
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
} // namespace Plugins::MiningControl

using namespace Plugins::MiningControl;

REFL_AUTO(type(PlayerBonus), field(Loot), field(Bonus), field(Rep), field(Ships), field(Items), field(Ammo))
REFL_AUTO(type(ZoneBonus), field(Zone), field(Bonus), field(ReplacementLoot), field(RechargeRate), field(CurrentReserve), field(MaxReserve), field(Mined))
REFL_AUTO(type(ZoneStats), field(Zone), field(CurrentReserve), field(Mined))
REFL_AUTO(type(MiningStats), field(Stats))
REFL_AUTO(type(Config), field(PlayerBonus), field(ZoneBonus), field(GenericFactor), field(PluginDebug));

DefaultDllMainSettings(LoadSettingsAfterStartup);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Mining Control");
	pi->shortName("mining_control");
	pi->mayUnload(true);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &LoadSettingsAfterStartup, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__MineAsteroid, &MineAsteroid);
	pi->emplaceHook(HookedCall::IServerImpl__SPMunitionCollision, &SPMunitionCollision);
}