#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	cpp::result<const std::list<CARGO_INFO>, Error> EnumCargo(const std::variant<uint, std::wstring>& player, int& iRemainingHoldSize)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		std::list<CARGO_INFO> cargo;

		for (const auto& item : Players[client].equipDescList.equip)
			cargo.push_back({item.sId, static_cast<int>(item.iCount), item.iArchId, item.fHealth, item.bMission, item.bMounted, item.szHardPoint});

		float fRemHold = 0;
		pub::Player::GetRemainingHoldSize(client, fRemHold);
		iRemainingHoldSize = (int)fRemHold;
		return cargo;
	}

	cpp::result<void, Error> RemoveCargo(const std::variant<uint, std::wstring>& player, ushort cargoId, int count)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		int iHold = 0;
		const auto cargo = EnumCargo(player, iHold);
		if (cargo.has_error())
		{
			return cpp::fail(cargo.error());
		}

		for (auto& item : cargo.value())
		{
			if ((item.iId == cargoId) && (item.iCount < count))
				count = item.iCount; // there are no more than that
		}

		pub::Player::RemoveCargo(client, cargoId, count);
		return {};
	}

	cpp::result<void, Error> AddCargo(const std::variant<uint, std::wstring>& player, uint iGoodId, int iCount, bool bMission)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		const GoodInfo* gi = nullptr;
		if (!(gi = GoodList::find_by_id(iGoodId)))
			return cpp::fail(Error::InvalidGood);

		bool bMultiCount = false;
		memcpy(&bMultiCount, reinterpret_cast<const char*>(gi) + 0x70, 1);

		uint iBase = 0;
		pub::Player::GetBase(client, iBase);
		uint iLocation = 0;
		pub::Player::GetLocation(client, iLocation);

		// The server checks the cargo when a player leaves a base. So the player leaves it for a moment, and gets the item meanwhile.
		if (iBase)
		{
			if (iLocation)
				Server.LocationExit(iLocation, client);
			Server.BaseExit(iBase, client);
			if (!Hk::Client::IsValidClientID(client)) // the server has kicked them for something else
				return cpp::fail(Error::PlayerNotLoggedIn);
		}

		if (bMultiCount)
		{
			int ret = 0;

			// Items for a mission and others of the same kind crash the server or the game if they are together
			for (const auto cargo = EnumCargo(player, ret); auto& item : cargo.value())
			{
				if ((item.iArchId == iGoodId) && (item.bMission != bMission))
				{
					RemoveCargo(player, static_cast<ushort>(item.iId), item.iCount);
					iCount += item.iCount;
				}
			}

			pub::Player::AddCargo(client, iGoodId, iCount, 1, bMission);
		}
		else
		{
			for (int i = 0; (i < iCount); i++)
				pub::Player::AddCargo(client, iGoodId, 1, 1, bMission);
		}

		if (iBase)
		{
			// The player comes back to the base

			Server.BaseEnter(iBase, client);
			if (iLocation)
				Server.LocationEnter(iLocation, client);
		}

		return {};
	}

	cpp::result<void, Error> AddCargo(const std::variant<uint, std::wstring>& player, const std::wstring& wscGood, int iCount, bool bMission)
	{
		uint iGoodId = ToInt(wscGood);
		if (!iGoodId)
			pub::GetGoodID(iGoodId, wstos(wscGood).c_str());
		if (!iGoodId)
			return cpp::fail(Error::InvalidGood);

		return AddCargo(player, iGoodId, iCount, bMission);
	}

	/**
	 * @brief Checks whether an item in a ship is the wanted one, is not mounted, and does not belong to a mission.
	 * @param item The item in the ship.
	 * @param archId The ID of the wanted item.
	 * @return True if that is the case.
	 */
	static bool IsInHold(const CARGO_INFO& item, uint archId)
	{
		return item.iArchId == archId && !item.bMounted && !item.bMission;
	}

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
				count += item.iCount;
		}
		return count;
	}

	bool TakeCargo(ClientId client, uint archId, int count)
	{
		if (CountCargo(client, archId) < count)
			return false;

		int remainingHoldSize = 0;
		const auto cargo = EnumCargo(client, remainingHoldSize);
		for (const auto& item : cargo.value())
		{
			if (count <= 0)
				break;
			if (!IsInHold(item, archId))
				continue;

			RemoveCargo(client, static_cast<ushort>(item.iId), std::min(item.iCount, count));
			count -= item.iCount;
		}
		return true;
	}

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

	bool HasMounted(ClientId client, uint archId)
	{
		int remainingHoldSize = 0;
		const auto cargo = EnumCargo(client, remainingHoldSize);
		return cargo.has_value() && std::ranges::any_of(cargo.value(), [archId](const CARGO_INFO& item) { return item.bMounted && item.iArchId == archId; });
	}

	cpp::result<void, Error> SetEquip(const std::variant<uint, std::wstring>& player, const st6::list<EquipDesc>& equip)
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
			SetEquipmentItem setEquipItem {};
			setEquipItem.iCount = item.iCount;
			setEquipItem.fHealth = item.fHealth;
			setEquipItem.iArchId = item.iArchId;
			setEquipItem.sId = item.sId;
			setEquipItem.bMounted = item.bMounted;
			setEquipItem.bMission = item.bMission;

			// Items in the cargo hold have no hardpoint. The length of a name includes the null at its end.
			const auto* hardPoint = reinterpret_cast<const byte*>(item.szHardPoint.value);
			setEquipItem.szHardPointLen = item.is_internal() ? 0 : static_cast<ushort>(strlen(item.szHardPoint.value) + 1);

			const auto* data = reinterpret_cast<const byte*>(&setEquipItem);
			items.insert(items.end(), data, data + sizeof(setEquipItem));
			items.insert(items.end(), hardPoint, hardPoint + setEquipItem.szHardPointLen);
		}

		FLPACKET* packet = FLPACKET::Create(sizeof(FlPacketSetEquipment::count) + items.size(), FLPACKET::FLPACKET_SERVER_SETEQUIPMENT);
		auto* setEquipment = reinterpret_cast<FlPacketSetEquipment*>(packet->content);
		setEquipment->count = static_cast<ushort>(equip.size());
		std::ranges::copy(items, setEquipment->items);

		if (packet->SendTo(client))
		{
			return {};
		}
		return cpp::fail(Error::UnknownError);
	}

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
		HookClient->Send_FLPACKET_SERVER_SETHULLSTATUS(client, data.fRelativeHealth);

		data.weaponGroup.value = weaponGroups.c_str();
		HookClient->Send_FLPACKET_COMMON_SET_WEAPON_GROUP(client, reinterpret_cast<uint>(weaponGroups.c_str()), static_cast<int>(weaponGroups.size()));

		// The server compares the ship and its equipment with what the player had when they docked, and doesn't save if they can't be bought at the base.
		CallMember<void>(SRV_ADDR(0x6FC30), &data);
		return PlayerRecalculateCRC(client);
	}

	cpp::result<void, Error> AddEquip(const std::variant<uint, std::wstring>& player, uint iGoodId, const std::string& scHardpoint)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if ((client == UINT_MAX) || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::CharacterNotSelected);

		if (!Players[client].iEnteredBase)
		{
			Players[client].iEnteredBase = Players[client].baseId;
			Server.ReqAddItem(iGoodId, scHardpoint.c_str(), 1, 1.0f, true, client);
			Players[client].iEnteredBase = 0;
		}
		else
		{
			Server.ReqAddItem(iGoodId, scHardpoint.c_str(), 1, 1.0f, true, client);
		}

		// The server compares this list with the equipment when it saves the character. Without this, it would kick the player for equipment that the base
		// doesn't sell.
		EquipDesc ed;
		ed.sId = Players[client].sLastEquipId;
		ed.iCount = 1;
		ed.iArchId = iGoodId;
		Players[client].lShadowEquipDescList.add_equipment_item(ed, false);

		return {};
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

		const auto* equipmentResaleFactor = reinterpret_cast<const float*>(reinterpret_cast<const char*>(hModServer) + 0x8AE7C);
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

		const auto* shipResaleFactor = reinterpret_cast<const float*>(reinterpret_cast<const char*>(hModServer) + 0x8AE78);
		return hull->fPrice * *shipResaleFactor;
	}

	cpp::result<const uint, Error> GetShipValue(const std::variant<uint, std::wstring>& player)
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

		const auto charFile = ReadCharFile(player);
		if (charFile.has_error())
		{
			return cpp::fail(charFile.error());
		}

		uint baseId = 0;
		for (const auto& line : charFile.value())
		{
			if (const auto [key, value] = SplitLine(line); (key == L"base" || key == L"last_base") && !value.empty())
			{
				baseId = CreateID(wstos(value).c_str());
				break;
			}
		}

		double total = 0;
		for (const auto& line : charFile.value())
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
