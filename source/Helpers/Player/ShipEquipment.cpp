#include "Helpers/Player/ShipEquipment.hpp"
#include "Helpers/Player/Player.hpp"

namespace Hk::ShipEquipment
{
	/**
	 * @brief Finds for which types of hardpoints a piece of equipment is made.
	 * @param equipment The equipment.
	 * @return The types. If there are several, it has none of its own and fits everywhere, like the turrets of stations and transports.
	 */
	static std::vector<HpAttachmentType> GetHardpointTypes(const Archetype::Equipment* equipment)
	{
		if (equipment->get_class_type() != Archetype::GUN)
			return {equipment->get_hp_type()};

		const auto* gun = static_cast<const Archetype::Gun*>(equipment);
		std::vector<HpAttachmentType> types;
		types.reserve(gun->get_number_of_hp_types());
		for (int i = 0; i < gun->get_number_of_hp_types(); i++)
			types.push_back(gun->get_hp_type_by_index(i));
		return types;
	}

	/**
	 * @brief Describes a type of hardpoints.
	 * @param type The type.
	 * @return For example "Gun".
	 */
	static std::string GetKind(int type)
	{
		if (type == hp_torpedo_special_1 || type == hp_torpedo)
			return "Torpedo";
		if (type == hp_torpedo_special_2)
			return "Cruise disruptor";
		if (type == hp_thruster)
			return "Thruster";
		if (type == hp_countermeasure_dropper)
			return "Countermeasures";
		if (type == hp_mine_dropper)
			return "Mines";
		if (type == hp_turret || (type >= hp_turret_special_1 && type <= hp_turret_special_10))
			return "Turret";
		const bool isShield = type >= hp_fighter_shield_special_1 || (type >= hp_shield_generator && type <= hp_freighter_shield_generator);
		return isShield ? "Shield" : "Gun";
	}

	/**
	 * @brief Describes a class of equipment that has no hardpoints of its own.
	 * @param type The class.
	 * @return For example "Engine".
	 */
	static std::string GetKind(Archetype::AClassType type)
	{
		switch (type)
		{
			case Archetype::ENGINE:
				return "Engine";
			case Archetype::POWER:
				return "Power plant";
			case Archetype::SCANNER:
				return "Scanner";
			case Archetype::TRACTOR:
				return "Tractor beam";
			case Archetype::LIGHT:
				return "Light";
			case Archetype::ARMOR:
				return "Armor";
			case Archetype::CARGO_POD:
				return "Cargo pod";
			case Archetype::CLOAKING_DEVICE:
				return "Cloak";
			case Archetype::REPAIR_DROID:
				return "Repair droid";
			case Archetype::ATTACHED_FX_EQUIP:
			case Archetype::INTERNAL_FX_EQUIP:
				return "Effect";
			default:
				return "Other";
		}
	}

	/** @brief A piece of equipment in the lists, and what the game knows about it. */
	struct ListedEquipment
	{
		const GameListItem* item;
		const Archetype::Equipment* archetype;
	};

	/**
	 * @brief Finds all equipment. FLServer opens a log file and writes a line for each ID that it doesn't know, which can take several milliseconds. So this is
	 * only done once for each ship.
	 * @param lists The lists of the game.
	 * @return The equipment that the game knows.
	 */
	static std::vector<ListedEquipment> GetAll(const GameLists& lists)
	{
		std::vector<ListedEquipment> all;
		for (const auto& item : lists.Get(GameList::Equipment))
		{
			if (const auto* archetype = Archetype::GetEquipment(item.id))
				all.push_back({&item, archetype});
		}
		return all;
	}

	/**
	 * @brief Finds all equipment of a class. If players can see names of such things, those without one are not made for them.
	 * @param type The class.
	 * @param all All equipment.
	 * @return The archetypes.
	 */
	static std::vector<uint> GetAllOfClass(Archetype::AClassType type, const std::vector<ListedEquipment>& all)
	{
		std::vector<const GameListItem*> items;
		for (const auto& [item, archetype] : all)
		{
			if (archetype->get_class_type() == type)
				items.push_back(item);
		}
		if (std::ranges::any_of(items, [](const auto* item) { return !item->name.empty(); }))
			std::erase_if(items, [](const auto* item) { return item->name.empty(); });

		std::vector<uint> choices;
		choices.reserve(items.size());
		for (const auto* item : items)
			choices.push_back(item->id);
		return choices;
	}

	/**
	 * @brief Finds the hardpoints of a ship for weapons, shields and all else that players can buy, and what fits there.
	 * @param ship The ship.
	 * @param all All equipment.
	 * @return The places, still empty.
	 */
	static std::vector<ShipSlot> GetHardpoints(const Archetype::Ship* ship, const std::vector<ListedEquipment>& all)
	{
		std::vector<ShipSlot> slots;
		std::map<int, std::vector<size_t>> slotsOfType;
		for (int type = hp_gun; type <= hp_freighter_shield_special_10; type++)
		{
			const auto* hardpoints = ship->get_legal_hps(static_cast<HpAttachmentType>(type));
			if (!hardpoints)
				continue;
			for (const auto& hardpoint : *hardpoints)
			{
				auto slot = std::ranges::find_if(slots, [&hardpoint](const ShipSlot& other) { return IsSameText(other.hardpoint, hardpoint.value); });
				if (slot == slots.end())
					slot = slots.insert(slots.end(), {hardpoint.value});
				slot->kind = GetKind(type); // For a torpedo and a cruise disruptor, this is the torpedo
				slotsOfType[type].push_back(slot - slots.begin());
			}
		}

		std::map<size_t, std::vector<uint>> unusual; // what fits everywhere, which is only offered if there is nothing better
		for (const auto& [item, archetype] : all)
		{
			// What isn't for sale is only for NPCs
			if (!GoodList_get()->find_by_archetype(item->id))
				continue;
			const auto types = GetHardpointTypes(archetype);
			std::set<size_t> fitting;
			for (const int type : types)
				fitting.insert(slotsOfType[type].begin(), slotsOfType[type].end());
			for (const size_t index : fitting)
				(types.size() > 1 ? unusual[index] : slots[index].choices).push_back(item->id);
		}
		for (const auto& [index, choices] : unusual)
		{
			if (slots[index].choices.empty())
				slots[index].choices = choices;
		}
		std::ranges::sort(slots, IsTextBefore, &ShipSlot::hardpoint);
		return slots;
	}

	/** @brief Finds everything that a ship can have, and where. */
	ShipLayout GetLayout(uint ship, const std::vector<CharacterItem>& equipment, const GameLists& lists)
	{
		const auto* archetype = Archetype::GetShip(ship);
		if (!archetype)
			return {ship};

		const auto all = GetAll(lists);
		ShipLayout layout {ship, archetype->fHoldSize, GetHardpoints(archetype, all)};
		std::map<Archetype::AClassType, std::vector<uint>> choices;

		// Engines, lights and so on have no list of hardpoints. So they can only be where the character has something, or where the ship has something when it
		// is sold.
		const auto place = [&](const CharacterItem& item, bool isMounted) {
			const auto* archetypeOfItem = Archetype::GetEquipment(item.archetype);
			const auto type = archetypeOfItem ? archetypeOfItem->get_class_type() : Archetype::ROOT;
			const auto kind = GetKind(type);
			const auto slot = std::ranges::find_if(layout.slots, [&](const ShipSlot& other) {
				const bool isSame = IsSameText(other.hardpoint, item.hardpoint) && (!item.hardpoint.empty() || other.kind == kind);
				return isSame && (!isMounted || !other.item.archetype);
			});
			if (slot != layout.slots.end())
			{
				if (isMounted)
					slot->item = item;
				return;
			}

			if (!choices.contains(type))
				choices[type] = GetAllOfClass(type, all);
			layout.slots.push_back({item.hardpoint, kind, isMounted ? item : CharacterItem {}, choices[type]});
		};
		for (const auto& item : equipment)
			place(item, true);
		for (const auto& item : GetStandard(ship))
			place(item, false);
		return layout;
	}

	/** @brief Finds with which equipment a ship is sold. */
	std::vector<CharacterItem> GetStandard(uint ship)
	{
		// This only finds the hull. What players buy is a good of its own, which has the hull and the equipment.
		std::vector<CharacterItem> equipment;
		const auto* hull = GoodList_get()->find_by_ship_arch(ship);
		if (!hull)
			return equipment;

		for (const auto* good : *GoodList_get()->get_list())
		{
			if (good->iType != GOODINFO_TYPE_SHIP || GoodList_get()->find_by_id(good->iHullGoodId) != hull)
				continue;
			for (const auto& item : good->edl.equip)
			{
				if (item.bMounted)
					equipment.push_back({item.iArchId, item.is_internal() ? "" : item.szHardPoint.value});
			}
			break;
		}
		return equipment;
	}

	/** @brief Finds how a good can be in a cargo hold. */
	std::optional<CargoType> GetCargoType(const GoodInfo* good)
	{
		const auto* equipment = good ? Archetype::GetEquipment(good->iArchId) : nullptr;
		return equipment ? std::optional<CargoType>({good->iArchId, equipment->fVolume, Player::IsCombinable(good)}) : std::nullopt;
	}

	/** @brief Finds what can be in a cargo hold. */
	std::vector<CargoType> GetCargoTypes(const GameLists& lists)
	{
		std::vector<CargoType> types;
		for (const auto& item : lists.Get(GameList::Equipment))
		{
			if (const auto type = GetCargoType(GoodList_get()->find_by_archetype(item.id)))
				types.push_back(*type);
		}
		return types;
	}

	/** @brief Puts something into a cargo hold. */
	void AddCargo(std::vector<CharacterItem>& cargo, const CargoType& type, uint count, bool isMission)
	{
		if (!type.isCombinable)
		{
			for (uint i = 0; i < count; i++)
				cargo.push_back({.archetype = type.archetype, .isMission = isMission});
			return;
		}

		for (const auto& item : cargo)
			count += item.archetype == type.archetype ? item.count : 0;
		std::erase_if(cargo, [&type](const CharacterItem& item) { return item.archetype == type.archetype; });
		cargo.push_back({.archetype = type.archetype, .count = count, .isMission = isMission});
	}

	/** @brief Finds how much room some cargo needs. */
	float GetVolume(const std::vector<CharacterItem>& cargo)
	{
		float volume = 0;
		for (const auto& item : cargo)
		{
			if (const auto* archetype = Archetype::GetEquipment(item.archetype))
				volume += archetype->fVolume * static_cast<float>(item.count);
		}
		return volume;
	}
} // namespace Hk::ShipEquipment
