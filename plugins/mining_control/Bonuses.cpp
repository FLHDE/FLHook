#include "MiningControl.hpp"

namespace Plugins::MiningControl
{
	/**
	 * @brief Finds the ammo of a gun.
	 * @param nickname The gun.
	 * @return The ID of the ammo, or 0 if it is not a gun.
	 */
	static uint GetAmmoId(const std::string& nickname)
	{
		const auto* equipment = Archetype::GetEquipment(CreateID(nickname.c_str()));
		if (!equipment || equipment->get_class_type() != Archetype::GUN)
			return 0;

		// These two values mean that the game has not set the ammo
		const uint ammo = static_cast<const Archetype::Gun*>(equipment)->iProjectileArchId;
		return ammo == 0xBAADF00D || ammo == 0x3E07E70 ? 0 : ammo;
	}

	/**
	 * @brief Checks whether this is something that can be on a ship but is not a gun.
	 * @param id The ID of the item.
	 * @return True if that is the case.
	 */
	static bool IsItem(uint id)
	{
		if (const auto* equipment = Archetype::GetEquipment(id))
			return equipment->get_class_type() != Archetype::GUN;
		return Archetype::GetSimple(id) != nullptr;
	}

	/** @brief Finds the IDs for the names in a bonus for players. */
	bool ReadPlayerBonus(PlayerBonus& bonus)
	{
		bonus.lootId = CreateID(bonus.loot.c_str());
		if (!Archetype::GetEquipment(bonus.lootId) && !Archetype::GetSimple(bonus.lootId))
		{
			Console::ConErr(std::format("Item '{}' not valid", bonus.loot));
			return false;
		}

		if (bonus.multiplier <= 0.0f)
		{
			Console::ConErr(std::format("{}:{:5f}: bonus not valid", bonus.loot, bonus.multiplier));
			return false;
		}

		if (!bonus.faction.empty())
		{
			pub::Reputation::GetReputationGroup(bonus.factionId, bonus.faction.c_str());
			if (bonus.factionId == UINT_MAX)
			{
				Console::ConErr(std::format("{}: reputation not valid", bonus.faction));
				return false;
			}
		}

		for (const auto& ship : bonus.ships)
		{
			if (const uint id = CreateID(ship.c_str()); Archetype::GetShip(id))
				bonus.shipIds.push_back(id);
			else
				Console::ConErr(std::format("{}: ship not valid", ship));
		}

		for (const auto& item : bonus.equipment)
		{
			if (const uint id = CreateID(item.c_str()); IsItem(id))
				bonus.equipmentIds.push_back(id);
			else
				Console::ConErr(std::format("{}: item not valid", item));
		}

		for (const auto& gun : bonus.guns)
		{
			if (const uint id = GetAmmoId(gun))
				bonus.ammoIds.push_back(id);
			else
				Console::ConErr(std::format("{}: ammo not valid", gun));
		}
		return true;
	}

	/** @brief Checks a bonus for a zone, and replaces values that make no sense. */
	bool ReadZoneBonus(ZoneBonus& bonus)
	{
		if (bonus.zone.empty())
		{
			Console::ConErr("Zone without name");
			return false;
		}

		if (bonus.multiplier <= 0.0f)
		{
			Console::ConErr(std::format("{}:{:.2f}: bonus not valid", bonus.zone, bonus.multiplier));
			return false;
		}

		if (!bonus.replacementLoot.empty())
			bonus.replacementLootId = CreateID(bonus.replacementLoot.c_str());
		if (bonus.rechargeRate <= 0.0f)
			bonus.rechargeRate = 50;
		if (bonus.maximumReserve <= 0.0f)
			bonus.maximumReserve = 100000;
		bonus.currentReserve = std::min(bonus.currentReserve, bonus.maximumReserve);
		return true;
	}
} // namespace Plugins::MiningControl
