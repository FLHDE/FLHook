#include "MiningControl.h"

namespace Plugins::MiningControl
{
	/** @ingroup MiningControl
	 * @brief Archetype::GetEquipment and the similar functions write a warning into flserver-errors.log for every ID that does not exist. Switch that off
	 * while we check the configuration.
	 */
	void ShowArchetypeWarnings(bool show)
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

	/** @ingroup MiningControl
	 * @brief Check a bonus for a zone and replace values that make no sense. Return false if the bonus cannot be used.
	 */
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
