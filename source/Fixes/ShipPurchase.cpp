#include "Fixes/Fixes.hpp"

namespace Fixes
{
	/** @brief Called when a player buys something. */
	void RememberBoughtShip(const SGFGoodBuyInfo& purchase, ClientId client)
	{
		TRY_HOOK
		{
			uint& boughtShip = ClientInfo[client].boughtShip;
			boughtShip = 0;
			const GoodInfo* package = GoodList::find_by_id(purchase.iGoodId);
			if (!package || package->iType != GOODINFO_TYPE_SHIP)
				return;
			if (const GoodInfo* hull = GoodList::find_by_id(package->iHullGoodId); hull && hull->iType == GOODINFO_TYPE_HULL)
				boughtShip = hull->shipGoodId;
		}
		CATCH_HOOK({})
	}

	/**
	 * @brief Finds how many nanobots or shield batteries a ship can have.
	 * @param ship The ship.
	 * @param item The nanobots or the batteries.
	 * @return The number, or nothing if the item is something else.
	 */
	static std::optional<int> GetLimit(const Archetype::Ship& ship, const EquipDesc& item)
	{
		const auto* equipment = Archetype::GetEquipment(item.iArchId);
		if (!equipment)
			return std::nullopt;
		if (equipment->get_class_type() == Archetype::REPAIR_KIT)
			return ship.iMaxNanobots;
		if (equipment->get_class_type() == Archetype::SHIELD_BATTERY)
			return ship.iMaxShieldBats;
		return std::nullopt;
	}

	/** @brief Called when the equipment of a player changes. */
	void RemoveExcessNanobots(EquipDescList& equipment, ClientId client)
	{
		TRY_HOOK
		{
			const uint boughtShip = std::exchange(ClientInfo[client].boughtShip, 0);
			const auto* ship = boughtShip && FLHookConfig::GetConst()->fixes.limitNanobots ? Archetype::GetShip(boughtShip) : nullptr;
			if (!ship)
				return;

			float refund = 0;
			auto& items = equipment.equip;
			for (auto item = items.begin(); item != items.end();)
			{
				const auto limit = GetLimit(*ship, *item);
				const int excess = limit ? item->iCount - *limit : 0;
				if (excess <= 0)
				{
					++item;
					continue;
				}

				if (const auto* good = GoodList::find_by_archetype(item->iArchId))
					refund += good->fPrice * static_cast<float>(excess);
				item->iCount = *limit;
				if (*limit)
					++item;
				else
					item = items.erase(item);
			}

			if (refund > 0)
				Hk::Player::AddCash(client, static_cast<uint>(std::ceil(refund)));
		}
		CATCH_HOOK({})
	}
} // namespace Fixes
