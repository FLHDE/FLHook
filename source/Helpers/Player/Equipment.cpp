#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Finds what is in the ship of a player. */
	cpp::result<const std::list<CargoInfo>, Error> EnumCargo(const PlayerRef& player, int& remainingHoldSize)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		std::list<CargoInfo> cargo;

		for (const auto& item : Players[client].equipDescList.equip)
			cargo.emplace_back(item.sId, static_cast<int>(item.iCount), item.iArchId, item.fHealth, item.bMission, item.bMounted, item.szHardPoint);

		float remainingHold = 0;
		pub::Player::GetRemainingHoldSize(client, remainingHold);
		remainingHoldSize = (int)remainingHold;
		return cargo;
	}

	/** @brief Takes something from the ship of a player. */
	cpp::result<void, Error> RemoveCargo(const PlayerRef& player, ushort cargoId, int count)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		int hold = 0;
		const auto cargo = EnumCargo(player, hold);
		if (cargo.has_error())
		{
			return cpp::fail(cargo.error());
		}

		for (auto& item : cargo.value())
		{
			if ((item.id == cargoId) && (item.count < count))
				count = item.count; // there are no more than that
		}

		pub::Player::RemoveCargo(client, cargoId, count);
		return {};
	}

	/** @brief Checks whether many of a good are one item in a ship. */
	bool IsCombinable(const GoodInfo* good)
	{
		return reinterpret_cast<const char*>(good)[0x70] != 0;
	}

	/** @brief Puts something in the cargo hold of a player. */
	cpp::result<void, Error> AddCargo(const PlayerRef& player, uint goodId, int count, bool isMission)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		const GoodInfo* good = nullptr;
		if (!(good = GoodList::find_by_id(goodId)))
			return cpp::fail(Error::InvalidGood);

		const bool isMultiCount = IsCombinable(good);

		uint baseId = 0;
		pub::Player::GetBase(client, baseId);
		uint locationId = 0;
		pub::Player::GetLocation(client, locationId);

		// The server checks the cargo when a player leaves a base. So the player leaves it for a moment, and gets the item meanwhile.
		if (baseId)
		{
			if (locationId)
				Server.LocationExit(locationId, client);
			Server.BaseExit(baseId, client);
			if (!Hk::Client::IsValidClientID(client)) // the server has kicked them for something else
				return cpp::fail(Error::PlayerNotLoggedIn);
		}

		if (isMultiCount)
		{
			int result = 0;

			// Items for a mission and others of the same kind crash the server or the game if they are together
			const auto cargo = EnumCargo(player, result);
			if (cargo.has_error())
				return cpp::fail(cargo.error());

			for (const auto& item : cargo.value())
			{
				if ((item.archId == goodId) && (item.isMission != isMission))
				{
					RemoveCargo(player, static_cast<ushort>(item.id), item.count);
					count += item.count;
				}
			}

			pub::Player::AddCargo(client, goodId, count, 1, isMission);
		}
		else
		{
			for (int i = 0; (i < count); i++)
				pub::Player::AddCargo(client, goodId, 1, 1, isMission);
		}

		if (baseId)
		{
			// The player comes back to the base

			Server.BaseEnter(baseId, client);
			if (locationId)
				Server.LocationEnter(locationId, client);
		}

		return {};
	}

	/** @brief Puts something in the cargo hold of a player. */
	cpp::result<void, Error> AddCargo(const PlayerRef& player, const std::wstring& good, int count, bool isMission)
	{
		uint goodId = ToInt(good);
		if (!goodId)
			pub::GetGoodID(goodId, ToNarrow(good).c_str());
		if (!goodId)
			return cpp::fail(Error::InvalidGood);

		return AddCargo(player, goodId, count, isMission);
	}

	/**
	 * @brief Checks whether an item in a ship is the wanted one, is not mounted, and does not belong to a mission.
	 * @param item The item in the ship.
	 * @param archId The ID of the wanted item.
	 * @return True if that is the case.
	 */
	static bool IsInHold(const CargoInfo& item, uint archId)
	{
		return item.archId == archId && !item.isMounted && !item.isMission;
	}

	/** @brief Counts how many of an item are in the cargo hold. */
	int CountCargo(ClientId client, uint archId)
	{
		int remainingHoldSize = 0;
		const auto cargo = EnumCargo(client, remainingHoldSize);
		if (cargo.has_error())
			return 0;

		int count = 0;
		for (const auto& item : cargo.value())
		{
			if (IsInHold(item, archId))
				count += item.count;
		}
		return count;
	}

	/** @brief Removes some of an item from the cargo hold. */
	bool TakeCargo(ClientId client, uint archId, int count)
	{
		int remainingHoldSize = 0;
		const auto cargo = EnumCargo(client, remainingHoldSize);
		if (cargo.has_error() || CountCargo(client, archId) < count)
			return false;

		for (const auto& item : cargo.value())
		{
			if (count <= 0)
				break;
			if (!IsInHold(item, archId))
				continue;

			RemoveCargo(client, static_cast<ushort>(item.id), std::min(item.count, count));
			count -= item.count;
		}
		return true;
	}

	/** @brief Finds how many of an item a ship can have, apart from the size of its cargo hold. */
	int64 GetCargoLimit(ClientId client, uint archId)
	{
		const auto* ship = Archetype::GetShip(Players[client].shipArchetype);
		const auto* item = Archetype::GetEquipment(archId);
		if (!item)
			return 0;

		switch (item->get_class_type())
		{
			case Archetype::REPAIR_KIT:
				return ship ? ship->iMaxNanobots : 0;
			case Archetype::SHIELD_BATTERY:
				return ship ? ship->iMaxShieldBats : 0;
			case Archetype::MUNITION:
			case Archetype::MINE:
			case Archetype::COUNTER_MEASURE:
				return MAX_PLAYER_AMMO;
			default:
				return std::numeric_limits<int64>::max();
		}
	}

	/** @brief Checks whether a player has mounted an item. */
	bool HasMounted(ClientId client, uint archId)
	{
		int remainingHoldSize = 0;
		const auto cargo = EnumCargo(client, remainingHoldSize);
		return cargo.has_value() && std::ranges::any_of(cargo.value(), [archId](const CargoInfo& item) { return item.isMounted && item.archId == archId; });
	}

	/** @brief Replaces everything in the ship of a player. */
	cpp::result<void, Error> SetEquip(const PlayerRef& player, const st6::list<EquipDesc>& equip)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if ((client == UINT_MAX) || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::CharacterNotSelected);

		// The server compares this list with the equipment when it saves the character
		if (&equip != &Players[client].lShadowEquipDescList.equip)
			Players[client].lShadowEquipDescList.equip = equip;

		if (&equip != &Players[client].equipDescList.equip)
			Players[client].equipDescList.equip = equip;

		// The items have different sizes, because the name of the hardpoint follows each of them.
		std::vector<byte> items;
		for (const auto& item : equip)
		{
			SetEquipmentItem packetItem {};
			packetItem.iCount = item.iCount;
			packetItem.fHealth = item.fHealth;
			packetItem.iArchId = item.iArchId;
			packetItem.sId = item.sId;
			packetItem.bMounted = item.bMounted;
			packetItem.bMission = item.bMission;

			// Items in the cargo hold have no hardpoint. The length of a name includes the null at its end.
			const auto* hardpoint = reinterpret_cast<const byte*>(item.szHardPoint.value);
			packetItem.szHardPointLen = item.is_internal() ? 0 : static_cast<ushort>(std::string_view(item.szHardPoint.value).size() + 1);

			const auto* data = reinterpret_cast<const byte*>(&packetItem);
			items.insert(items.end(), data, data + sizeof(packetItem));
			items.insert(items.end(), hardpoint, hardpoint + packetItem.szHardPointLen);
		}

		FLPacket* packet = FLPacket::Create(sizeof(FlPacketSetEquipment::count) + items.size(), FLPacket::FLPACKET_SERVER_SETEQUIPMENT);
		auto* setEquipment = reinterpret_cast<FlPacketSetEquipment*>(packet->content);
		setEquipment->count = static_cast<ushort>(equip.size());
		std::ranges::copy(items, setEquipment->items);

		if (packet->SendTo(client))
		{
			return {};
		}
		return cpp::fail(Error::UnknownError);
	}

	/**
	 * @brief Lets the server accept the ship and the equipment of a player as they are now. It compares them with what the player had when they docked, takes
	 * it for cheating if they can't be bought at the base or are worth more, and doesn't save the character any more.
	 * @param client The player.
	 */
	static void AcceptChanges(ClientId client)
	{
		CallMember<void>(SRV_ADDR(0x6FC30), &Players[client]);
		PlayerRecalculateCRC(client);
	}

	/** @brief Replaces the ship of a docked player and everything in it. */
	cpp::result<void, Error> SetShip(ClientId client, uint shipArchetype, const EquipDescVector& equipment, const std::string& weaponGroups)
	{
		if (Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::CharacterNotSelected);

		auto& data = Players[client];
		if (!data.baseId)
			return cpp::fail(Error::PlayerNotDocked);

		if (!Archetype::GetShip(shipArchetype) || pub::Player::SetShipAndLoadout(client, shipArchetype, equipment) != 0)
			return cpp::fail(Error::InvalidShip);

		data.fRelativeHealth = 1.0f;
		hookClient->Send_FLPACKET_SERVER_SETHULLSTATUS(client, data.fRelativeHealth);

		data.weaponGroup.value = weaponGroups.c_str();
		hookClient->Send_FLPACKET_COMMON_SET_WEAPON_GROUP(client, reinterpret_cast<uint>(weaponGroups.c_str()), static_cast<int>(weaponGroups.size()));

		AcceptChanges(client);
		return {};
	}

	/** @brief Mounts a piece of equipment on the ship of a player. */
	cpp::result<void, Error> AddEquip(const PlayerRef& player, uint goodId, const std::string& hardpoint)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if ((client == UINT_MAX) || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::CharacterNotSelected);

		auto& data = Players[client];
		const uint enteredBase = std::exchange(data.iEnteredBase, data.iEnteredBase ? data.iEnteredBase : data.baseId);
		Server.ReqAddItem(goodId, hardpoint.c_str(), 1, 1.0f, true, client);
		AcceptChanges(client);
		data.iEnteredBase = enteredBase;
		return {};
	}

	/** @brief Calculates what it costs to repair the ship of a player with its equipment. */
	uint GetRepairCost(ClientId client, bool isDestroyed)
	{
		// The hull costs something else at each base
		float hullCost = 0.33f;
		if (const auto base = GetCurrentBase(client); base.has_value())
			hullCost = BaseDataList_get()->get_base_data(base.value())->get_ship_repair_cost();

		const auto& player = Players[client];
		const float hullDamage = isDestroyed ? 1 : 1 - player.fRelativeHealth;
		auto cost = static_cast<uint>(hullDamage * Archetype::GetShip(player.shipArchetype)->fHitPoints * hullCost);

		for (const auto& item : player.equipDescList.equip)
		{
			const GoodInfo* good = item.bMounted ? GoodList_get()->find_by_archetype(item.iArchId) : nullptr;
			if (good)
				cost += static_cast<uint>(good->fPrice * (isDestroyed ? 1 : 1 - item.fHealth) / 3);
		}
		return cost;
	}

	/**
	 * @brief Repairs the equipment of a player.
	 * @param client The player.
	 */
	static void RepairEquipment(ClientId client)
	{
		auto& equip = Players[client].equipDescList.equip;

		bool isDamaged = false;
		st6::vector<EquipDesc> repairedItems;
		for (auto& item : equip)
		{
			if (item.bMounted && item.fHealth != 1)
			{
				isDamaged = true;
				item.fHealth = 1.0f;
			}
			repairedItems.push_back(item);
		}

		if (!isDamaged)
			return;

		if (&equip != &Players[client].lShadowEquipDescList.equip)
			Players[client].lShadowEquipDescList.equip = equip;

		hookClient->Send_FLPACKET_SERVER_SETEQUIPMENT(client, repairedItems);
	}

	/**
	 * @brief Repairs the parts of the ship of a player, for example its wings.
	 * @param client The player.
	 */
	static void RepairCollisionGroups(ClientId client)
	{
		auto& playerCollision = Players[client].collisionGroupDesc.data;
		if (playerCollision.empty())
			return;

		st6::list<XCollision> collisionGroups;
		for (auto& group : playerCollision)
		{
			group.health = 1.0f;
			collisionGroups.push_back({group.id, group.health});
		}
		hookClient->Send_FLPACKET_SERVER_SETCOLLISIONGROUPS(client, collisionGroups);
	}

	/** @brief Repairs the ship of a player with its equipment and all of its parts, for example the wings. */
	void RepairShip(ClientId client)
	{
		RepairEquipment(client);
		RepairCollisionGroups(client);

		if (Players[client].fRelativeHealth < 1.0f)
		{
			Players[client].fRelativeHealth = 1.0f;
			hookClient->Send_FLPACKET_SERVER_SETHULLSTATUS(client, 1.0f);
		}
	}

	/**
	 * @brief Splits a line of the file of a character, like "cargo = 2215091209, 5", at the equals sign.
	 * @param line The line.
	 * @return What is before and after it.
	 */
	static std::pair<std::wstring, std::wstring> SplitLine(const std::wstring& line)
	{
		const auto equalsSign = line.find(L'=');
		return {Trim(line.substr(0, equalsSign)), equalsSign == std::wstring::npos ? L"" : Trim(line.substr(equalsSign + 1))};
	}

	/**
	 * @brief Finds what a base pays for goods or equipment.
	 * @param baseId The base.
	 * @param archId The ID of the item.
	 * @param count How many.
	 * @return The number of credits.
	 */
	static double GetResaleValue(BaseId baseId, uint archId, uint count)
	{
		float price = 0;
		if (!baseId || !archId || pub::Market::GetPrice(baseId, Arch2Good(archId), price) != 0)
			return 0;

		if (arch_is_combinable(archId))
			return static_cast<double>(price) * count;

		const auto* equipmentResaleFactor = reinterpret_cast<const float*>(reinterpret_cast<const char*>(serverDll) + 0x8AE7C);
		return price * *equipmentResaleFactor;
	}

	/**
	 * @brief Finds what a base pays for a ship without its equipment.
	 * @param shipArchId The type of the ship.
	 * @return The number of credits.
	 */
	static double GetHullResaleValue(uint shipArchId)
	{
		const GoodInfoList* goods = GoodList_get();
		const GoodInfo* ship = goods ? goods->find_by_ship_arch(shipArchId) : nullptr;
		const GoodInfo* hull = ship ? GoodList::find_by_id(ship->iArchId) : nullptr;
		if (!hull)
			return 0;

		const auto* shipResaleFactor = reinterpret_cast<const float*>(reinterpret_cast<const char*>(serverDll) + 0x8AE78);
		return hull->fPrice * *shipResaleFactor;
	}

	/** @brief Finds what a player owns: the credits, and what they would get for the ship, the equipment and the cargo at their last base. */
	cpp::result<const uint, Error> GetShipValue(const PlayerRef& player)
	{
		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX && !Hk::Client::IsInCharSelectMenu(client))
		{
			// It does not matter whether this works. If something is wrong with the file, ReadCharFile reports it.
			SaveChar(player);

			if (!Hk::Client::IsValidClientID(client))
			{
				return cpp::fail(Error::UnknownError);
			}
		}

		const auto characterFile = ReadCharFile(player);
		if (characterFile.has_error())
		{
			return cpp::fail(characterFile.error());
		}

		uint baseId = 0;
		for (const auto& line : characterFile.value())
		{
			if (const auto [key, value] = SplitLine(line); (key == L"base" || key == L"last_base") && !value.empty())
			{
				baseId = CreateID(ToNarrow(value).c_str());
				break;
			}
		}

		double total = 0;
		for (const auto& line : characterFile.value())
		{
			const auto [key, value] = SplitLine(line);
			if (key == L"money")
				total += ToUInt(value);
			else if (key == L"ship_archetype")
				total += GetHullResaleValue(ToUInt(value));
			else if (key == L"cargo" || key == L"equip")
				total += GetResaleValue(baseId, ToUInt(GetParam(value, L',', 0)), ToUInt(Trim(GetParam(value, L',', 1))));
		}
		return static_cast<uint>(total);
	}
} // namespace Hk::Player
