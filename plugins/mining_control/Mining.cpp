#include "MiningControl.hpp"

namespace Plugins::MiningControl
{
	/**
	 * @brief Checks whether an item is mounted.
	 * @param cargoList The cargo and the equipment.
	 * @param archId The item.
	 * @return True if that is the case.
	 */
	static bool ContainsEquipment(const std::list<CargoInfo>& cargoList, uint archId)
	{
		return std::ranges::any_of(cargoList, [archId](const CargoInfo& item) { return item.isMounted && item.archId == archId; });
	}

	/**
	 * @brief Checks whether the player has the reputation, the ship and the equipment that a bonus needs.
	 * @param bonus The bonus.
	 * @param reputation The faction that the player belongs to.
	 * @param shipId The type of the ship.
	 * @param cargoList The cargo and the equipment.
	 * @return True if that is the case.
	 */
	static bool CanGetBonus(const PlayerBonus& bonus, uint reputation, uint shipId, const std::list<CargoInfo>& cargoList)
	{
		return (bonus.faction.empty() || bonus.factionId == reputation) &&
		    (bonus.ships.empty() || std::ranges::find(bonus.shipIds, shipId) != bonus.shipIds.end()) &&
		    std::ranges::all_of(bonus.equipmentIds, [&cargoList](uint item) { return ContainsEquipment(cargoList, item); });
	}

	/**
	 * @brief Finds out which bonuses a player can get, if this has not been done since they left the base.
	 * @param client The player.
	 */
	static void CheckClientSetup(ClientId client)
	{
		auto& data = global->clients[client];
		if (data.isSetUp)
			return;
		data.isSetUp = true;

		const auto shipId = Hk::Player::GetShipID(client);
		int remainingHoldSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, remainingHoldSize);
		if (shipId.has_error() || cargo.has_error())
			return;

		uint reputation = UINT_MAX;
		if (const auto shipObj = Hk::Client::GetInspect(client); shipObj.has_value())
			shipObj.value()->get_affiliation(reputation);

		if (global->config.debugLevel > 1)
		{
			Console::ConInfo(std::format("client={} reputation={} shipId={} cargo:", client, reputation, shipId.value()));
			for (const auto& item : cargo.value())
				Console::ConInfo(std::to_string(item.archId));
		}

		for (const auto& bonus : global->playerBonuses)
		{
			if (!CanGetBonus(bonus, reputation, shipId.value(), cargo.value()))
				continue;

			data.bonuses.push_back(bonus);
			if (global->config.debugLevel > 1)
				Console::ConInfo(std::format("client={} LootId={} Bonus={}", client, bonus.lootId, bonus.multiplier));
		}

		if (Hk::Admin::GetAdmin(client).has_value())
			data.debug = global->config.debugLevel;
	}

	/**
	 * @brief Finds the state of a field. Fields without settings get the default values. They have no name, so they are not saved.
	 * @param zoneId The zone.
	 * @return The state.
	 */
	static ZoneBonus& GetField(uint zoneId)
	{
		const auto [field, isNew] = global->zones.try_emplace(zoneId);
		if (isNew)
			field->second.zone.clear();
		return field->second;
	}

	/**
	 * @brief Finds the zone with the asteroids around a position.
	 * @param system The system.
	 * @param position The position.
	 * @return The zone, or null if there is nothing to mine.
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

	/**
	 * @brief Finds the bonus of a player.
	 * @param client The player.
	 * @param lootId What they mine.
	 * @param ammoId The ammo of the gun that they use.
	 * @return The bonus, or null if they get none.
	 */
	static const PlayerBonus* GetPlayerBonus(ClientId client, uint lootId, uint ammoId)
	{
		const auto& data = global->clients[client];
		bool isRightShip = false;
		for (const auto& bonus : data.bonuses)
		{
			if (bonus.lootId != lootId)
				continue;

			if (std::ranges::find(bonus.ammoIds, ammoId) != bonus.ammoIds.end())
				return &bonus;
			isRightShip = true;
		}

		if (data.debug)
			PrintUserCmdText(client, isRightShip ? L"* Wrong gun" : L"* Wrong ship/equip/rep");
		return nullptr;
	}

	/**
	 * @brief Finds out who gets the ore: the player that the miner has targeted if they are near, otherwise the miner.
	 * @param client The miner.
	 * @param ship The ship of the miner.
	 * @return The player who gets it.
	 */
	static uint GetReceiver(ClientId client, ShipId ship)
	{
		const auto target = Hk::Player::GetTargetClientID(client);
		if (target.has_error())
			return client;

		const auto distance = Hk::Math::Distance3DByShip(ship, ClientInfo[target.value()].ship);
		return distance.has_value() && distance.value() < 1000.0f ? target.value() : client;
	}

	/**
	 * @brief Writes to the log if a player mines faster than it should be possible.
	 * @param client The player.
	 * @param position The position.
	 * @param zone Where they mine.
	 */
	static void CheckMiningRate(ClientId client, const Vector& position, const Universe::IZone& zone)
	{
		auto& data = global->clients[client];
		data.mineAsteroidEvents++;

		const uint now = Hk::Time::GetUnixSeconds();
		if (data.mineAsteroidSampleStart >= now)
			return;

		if (const float average = static_cast<float>(data.mineAsteroidEvents) / 30.0f; average > 2.0f)
		{
			const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
			AddLog(LogType::Normal,
			    LogLevel::Info,
			    std::format("High mining rate charname={} rate={:.1f}/sec location={:.1f},{:.1f},{:.1f} system={} zone={}",
			        ToNarrow(characterName),
			        average,
			        position.x,
			        position.y,
			        position.z,
			        zone.systemId,
			        zone.iZoneId));
		}

		data.mineAsteroidSampleStart = now + 30;
		data.mineAsteroidEvents = 0;
	}

	/**
	 * @brief Puts the ore into the cargo hold, as far as there is space.
	 * @param client The miner.
	 * @param receiver The player who gets it.
	 * @param lootId The ore.
	 * @param count How much it is.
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

	/**
	 * @brief Calculates how much a player gets for a hit, and takes it out of the zone.
	 * @param client The player.
	 * @param ship The ship.
	 * @param position The position.
	 * @param zone Where they mine.
	 * @param ammoId The ammo of the gun that they use.
	 */
	static void Mine(ClientId client, ShipId ship, const Vector& position, const Universe::IZone& zone, uint ammoId)
	{
		auto& data = global->clients[client];

		// If something else than a rock that can be mined is shot, we do not have a mining event
		if (data.pendingMineAsteroidEvents == 0)
			return;
		data.pendingMineAsteroidEvents--;

		ZoneBonus& field = GetField(zone.iZoneId);
		const uint lootId = field.replacementLootId ? field.replacementLootId : zone.lootableZone->dynamic_loot_commodity;
		const auto* bonus = GetPlayerBonus(client, lootId, ammoId);

		// The emptier the field, the less there is to find
		const float zoneBonus = field.multiplier * (field.currentReserve / field.maximumReserve);
		const float playerBonus = bonus ? bonus->multiplier : 0.5f;
		const float random = Hk::Math::RandomFloat(0, 1);
		auto lootCount =
		    static_cast<int>(random * global->config.multiplier * zoneBonus * playerBonus * static_cast<float>(zone.lootableZone->dynamic_loot_count2));

		lootCount = std::min(lootCount, static_cast<int>(field.currentReserve));
		field.currentReserve -= static_cast<float>(lootCount);
		field.mined += static_cast<float>(lootCount);

		if (data.debug)
		{
			PrintUserCmdText(client,
			    std::format(L"* fRand={} fGenericBonus={} fPlayerBonus={} fZoneBonus={} iLootCount={} LootId={}/{} CurrentReserve={:.1f}",
			        random,
			        global->config.multiplier,
			        playerBonus,
			        zoneBonus,
			        lootCount,
			        lootId,
			        zone.lootableZone->dynamic_loot_container,
			        field.currentReserve));
		}

		CheckMiningRate(client, position, zone);

		if (lootCount)
			GiveLoot(client, bonus ? GetReceiver(client, ship) : client, lootId, lootCount);
	}

	/** @brief Called when a gun hits something. */
	void SPMunitionCollision(struct SSPMunitionCollisionInfo const& collisionInfo, ClientId& client)
	{
		if (collisionInfo.dwTargetShip != 0)
			return;

		global->returnCode = ReturnCode::SkipAll;

		CheckClientSetup(client);

		const auto ship = Hk::Player::GetShip(client);
		const auto system = Hk::Player::GetSystem(client);
		const auto location = Hk::Solar::GetLocation(client, IdType::Client);
		if (ship.has_error() || system.has_error() || location.has_error())
			return;

		const auto& position = location.value().first;
		if (const auto* zone = GetMineableZone(system.value(), position))
			Mine(client, ship.value(), position, *zone, collisionInfo.iProjectileArchId);
	}

	/** @brief Called when an asteroid is mined. */
	void MineAsteroid([[maybe_unused]] SystemId& clientSystemId, [[maybe_unused]] const class Vector& position, [[maybe_unused]] const uint& crateId,
	    [[maybe_unused]] const uint& lootId, [[maybe_unused]] const uint& count, ClientId& client)
	{
		global->returnCode = ReturnCode::SkipAll;
		global->clients[client].pendingMineAsteroidEvents += 4;
	}
} // namespace Plugins::MiningControl
