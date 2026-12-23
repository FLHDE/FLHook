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
		memcpy(&bMultiCount, (char*)gi + 0x70, 1);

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
		typedef bool(__stdcall * _AddCargoDocked)(uint iGoodId, CacheString * &hardpoint, int iNumItems, float fHealth, int bMounted, int bMission, uint iOne);
		static _AddCargoDocked AddCargoDocked = nullptr;
		if (!AddCargoDocked)
			AddCargoDocked = (_AddCargoDocked)((char*)hModServer + 0x6EFC0);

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

		float fValue = 0.0f;

		uint iBaseId = 0;

		const auto lstCharFile = ReadCharFile(player);
		if (lstCharFile.has_error())
		{
			return cpp::fail(lstCharFile.error());
		}

		for (const auto& line : lstCharFile.value())
		{
			std::wstring wscKey = Trim(line.substr(0, line.find(L'=')));
			if (wscKey == L"base" || wscKey == L"last_base")
			{
				int iFindEqual = line.find(L'=');
				if (iFindEqual == -1)
				{
					continue;
				}

				if ((iFindEqual + 1) >= (int)line.size())
				{
					continue;
				}

				iBaseId = CreateID(wstos(Trim(line.substr(iFindEqual + 1))).c_str());
				break;
			}
		}

		for (const auto& line : lstCharFile.value())
		{
			std::wstring wscKey = Trim(line.substr(0, line.find(L'=')));
			if (wscKey == L"cargo" || wscKey == L"equip")
			{
				int iFindEqual = line.find(L'=');
				if (iFindEqual == -1)
				{
					continue;
				}
				int iFindComma = line.find(L',', iFindEqual);
				if (iFindComma == -1)
				{
					continue;
				}
				uint iGoodId = ToUInt(Trim(line.substr(iFindEqual + 1, iFindComma)));
				uint iGoodCount = ToUInt(Trim(line.substr(iFindComma + 1, line.find(L',', iFindComma + 1))));

				float fItemValue = 0.0f;
				if (iBaseId && iGoodId && pub::Market::GetPrice(iBaseId, Arch2Good(iGoodId), fItemValue) == 0)
				{
					if (arch_is_combinable(iGoodId))
					{
						fValue += fItemValue * static_cast<float>(iGoodCount);
					}
					else
					{
						float const* fResaleFactor = (float*)((char*)hModServer + 0x8AE7C);
						fValue += fItemValue * (*fResaleFactor);
					}
				}
			}
			else if (wscKey == L"money")
			{
				int iFindEqual = line.find(L'=');
				if (iFindEqual == -1)
				{
					continue;
				}
				uint fItemValue = ToUInt(Trim(line.substr(iFindEqual + 1)));
				fValue += fItemValue;
			}
			else if (wscKey == L"ship_archetype")
			{
				uint shipArchId = ToUInt(Trim(line.substr(line.find(L'=') + 1, line.length())));
				if (const GoodInfoList* goodList = GoodList_get(); goodList)
				{
					const GoodInfo* gi = goodList->find_by_ship_arch(shipArchId);
					if (gi)
					{
						gi = GoodList::find_by_id(gi->iArchId);
						if (gi)
						{
							auto fResaleFactor = (float*)((char*)hModServer + 0x8AE78);
							float fItemValue = gi->fPrice * (*fResaleFactor);
							fValue += fItemValue;
						}
					}
				}
			}
		}

		return static_cast<uint>(fValue);
	}
} // namespace Hk::Player
