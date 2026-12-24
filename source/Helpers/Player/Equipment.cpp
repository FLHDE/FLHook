#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	struct EQ_ITEM
	{
		EQ_ITEM* next;
		uint i2;
		ushort s1;
		ushort sId;
		uint iGoodId;
		CacheString hardpoint;
		bool bMounted;
		char sz[3];
		float fStatus;
		uint iCount;
		bool bMission;
	};

	cpp::result<const std::list<CARGO_INFO>, Error> EnumCargo(const std::variant<uint, std::wstring>& player, int& iRemainingHoldSize)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		std::list<CARGO_INFO> cargo;

		char* szClassPtr = nullptr;
		memcpy(&szClassPtr, &Players, 4);
		szClassPtr += 0x418 * (client - 1);

		EQ_ITEM* eqLst = nullptr;
		memcpy(&eqLst, szClassPtr + 0x27C, 4);
		EQ_ITEM* eq = nullptr;
		eq = eqLst->next;
		while (eq != eqLst)
		{
			CARGO_INFO ci = {eq->sId, (int)eq->iCount, eq->iGoodId, eq->fStatus, eq->bMission, eq->bMounted, eq->hardpoint};
			cargo.push_back(ci);

			eq = eq->next;
		}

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
				count = item.iCount; // trying to remove more than actually there
		}

		pub::Player::RemoveCargo(client, cargoId, count);
		return {};
	}

	cpp::result<void, Error> AddCargo(const std::variant<uint, std::wstring>& player, uint iGoodId, int iCount, bool bMission)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		// add
		const GoodInfo* gi = nullptr;
		if (!(gi = GoodList::find_by_id(iGoodId)))
			return cpp::fail(Error::InvalidGood);

		bool bMultiCount = false;
		memcpy(&bMultiCount, reinterpret_cast<const char*>(gi) + 0x70, 1);

		uint iBase = 0;
		pub::Player::GetBase(client, iBase);
		uint iLocation = 0;
		pub::Player::GetLocation(client, iLocation);

		// trick cheat detection
		if (iBase)
		{
			if (iLocation)
				Server.LocationExit(iLocation, client);
			Server.BaseExit(iBase, client);
			if (!Hk::Client::IsValidClientID(client)) // got cheat kicked
				return cpp::fail(Error::PlayerNotLoggedIn);
		}

		if (bMultiCount)
		{
			// it's a good that can have multiple units(commodities missile ammo, etc)
			int ret = 0;

			// we need to do this, else server or client may crash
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
			// player docked on base
			///////////////////////////////////////////////////
			// fix, else we get anti-cheat msg when undocking
			// this DOES NOT disable anti-cheat-detection, we're
			// just making some adjustments so that we dont get kicked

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

		// Update FLHook's lists to make anticheat pleased.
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

		// Add to check-list which is being compared to the users equip-list when
		// saving char to fix "Ship or Equipment not sold on base" kick
		EquipDesc ed;
		ed.sId = Players[client].sLastEquipId;
		ed.iCount = 1;
		ed.iArchId = iGoodId;
		Players[client].lShadowEquipDescList.add_equipment_item(ed, false);

		return {};
	}

	cpp::result<void, Error> AddEquip(const std::variant<uint, std::wstring>& player, uint iGoodId, const std::string& scHardpoint, bool bMounted)
	{
		using _AddCargoDocked = bool(__stdcall*)(uint iGoodId, CacheString * &hardpoint, int iNumItems, float fHealth, int bMounted, int bMission, uint iOne);
		static const auto AddCargoDocked = reinterpret_cast<_AddCargoDocked>(SRV_ADDR(0x6EFC0));

		ClientId client = Hk::Client::ExtractClientID(player);
		if (client == UINT_MAX || Hk::Client::IsInCharSelectMenu(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		uint iBase = 0;
		pub::Player::GetBase(client, iBase);
		uint iLocation = 0;
		pub::Player::GetLocation(client, iLocation);

		if (iLocation)
			Server.LocationExit(iLocation, client);
		if (iBase)
			Server.BaseExit(iBase, client);
		if (!Hk::Client::IsValidClientID(client))
			return cpp::fail(Error::PlayerNotLoggedIn);

		PlayerData* pd = &Players[client];
		const char* p = scHardpoint.c_str();
		CacheString hardpoint {};
		hardpoint.value = StringAlloc(p, false);

		int iOne = 1;
		int iMounted = bMounted;
		float fHealth = 1;
		CacheString* pHP = &hardpoint;
		__asm {
		push iOne
		push iMounted
		push iOne
		push fHealth
		push iOne
		push pHP
		push iGoodId
		mov ecx, pd
		call AddCargoDocked
		}

		if (iBase) Server.BaseEnter(iBase, client);
		if (iLocation)
			Server.LocationEnter(iLocation, client);

		return {};
	}

	/** Split a line of a character file like "cargo = 2215091209, 5" at the equals sign */
	static std::pair<std::wstring, std::wstring> SplitLine(const std::wstring& line)
	{
		const auto equalsSign = line.find(L'=');
		return {Trim(line.substr(0, equalsSign)), equalsSign == std::wstring::npos ? L"" : Trim(line.substr(equalsSign + 1))};
	}

	/** Return what a base pays for goods or equipment */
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

	/** Return what a base pays for a ship without its equipment */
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

	/** Return the money of a player plus what they would get for their ship, equipment and cargo at their (last) base */
	cpp::result<const uint, Error> GetShipValue(const std::variant<uint, std::wstring>& player)
	{
		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX && !Hk::Client::IsInCharSelectMenu(client))
		{
			// Note: deliberately ignore SaveChar's result. SaveChar rethrows on
			// failure (after restoring its code patch), and ReadCharFile below
			// reports any real problem. Returning early here would change the
			// error code callers see for cases that already worked.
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
