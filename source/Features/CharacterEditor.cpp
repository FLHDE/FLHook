#include "Features/CharacterEditor.hpp"
#include "Helpers/Player/Player.hpp"

namespace CharacterEditor
{
	/**
	 * @brief Reads an ID. The server writes numbers, but the files of new characters have nicknames.
	 * @param text The number or the nickname.
	 * @return The ID.
	 */
	static uint ToId(const std::string& text)
	{
		const bool isNumber = !text.empty() && std::ranges::all_of(text, [](char letter) { return letter >= '0' && letter <= '9'; });
		return isNumber ? strtoul(text.c_str(), nullptr, 10) : CreateID(text.c_str());
	}

	/**
	 * @brief Takes a value with commas apart.
	 * @param text The value.
	 * @param count How many parts it has. Those that are missing are empty.
	 * @return The parts.
	 */
	static std::vector<std::string> SplitValue(const std::string& text, size_t count)
	{
		std::vector<std::string> parts;
		std::istringstream stream(text);
		for (std::string part; std::getline(stream, part, ',');)
			parts.push_back(Trim(part));
		parts.resize(std::max(parts.size(), count));
		return parts;
	}

	/**
	 * @brief Reads a number that can be missing.
	 * @param text The text.
	 * @param otherwise The number if there is none.
	 * @return The number.
	 */
	static float ToFloat(const std::string& text, float otherwise)
	{
		return text.empty() ? otherwise : strtof(text.c_str(), nullptr);
	}

	/**
	 * @brief Reads what can be changed about a character.
	 * @param file The content of the file.
	 * @return The character without the name.
	 */
	static CharacterDetails GetDetails(const CharacterFile& file)
	{
		CharacterDetails details;
		details.credits = strtoul(file.Get("money").c_str(), nullptr, 10);
		details.system = file.Get("system");
		details.base = file.Get("base");
		const auto position = SplitValue(file.Get("pos"), 3);
		details.position = {ToFloat(position[0], 0), ToFloat(position[1], 0), ToFloat(position[2], 0)};
		details.ship = ToId(file.Get("ship_archetype"));

		for (const auto& line : file.GetAll("equip"))
		{
			const auto parts = SplitValue(line, 3);
			// The files of new characters say "internal"
			const auto hardpoint = _stricmp(parts[1].c_str(), "internal") == 0 ? "" : parts[1];
			details.equipment.push_back({ToId(parts[0]), hardpoint, 1, ToFloat(parts[2], 1)});
		}
		for (const auto& line : file.GetAll("cargo"))
		{
			const auto parts = SplitValue(line, 5);
			details.cargo.push_back({ToId(parts[0]), "", static_cast<uint>(strtoul(parts[1].c_str(), nullptr, 10)), ToFloat(parts[2], 1), parts[4] == "1"});
		}
		for (const auto& line : file.GetAll("house"))
		{
			const auto parts = SplitValue(line, 2);
			details.reputation[ToLower(parts[1])] = ToFloat(parts[0], 0);
		}
		return details;
	}

	/**
	 * @brief Finds a place in space near a base.
	 * @param nickname The nickname of the base.
	 * @return The place, which is the middle of the system if there is no such base.
	 */
	static Vector GetPlaceAbove(const std::string& nickname)
	{
		constexpr float DISTANCE = 1000;

		Vector position {};
		if (const auto* base = Universe::get_base(CreateID(nickname.c_str())); base && base->lSpaceObjId)
		{
			Matrix orientation {};
			float radius = 0;
			Vector center {};
			pub::SpaceObj::GetLocation(base->lSpaceObjId, position, orientation);
			pub::SpaceObj::GetRadius(base->lSpaceObjId, radius, center);
			position.y += radius + DISTANCE;
		}
		return position;
	}

	/** @brief Checks whether somebody plays with a character right now. */
	bool IsOnline(const std::wstring& character)
	{
		return Hk::Client::ExtractClientID(character) != UINT_MAX;
	}

	/** @brief Reads a character. */
	cpp::result<CharacterDetails, Error> Read(const std::wstring& character)
	{
		if (IsOnline(character))
			Hk::Player::SaveChar(character);

		const auto account = Hk::Client::GetAccountByCharName(character);
		if (account.has_error())
			return cpp::fail(account.error());
		const auto file = CharacterFile::Read(Hk::Client::GetCharFilePath(account.value(), character));
		if (!file.IsValid())
			return cpp::fail(Error::CouldNotDecodeCharFile);

		auto details = GetDetails(file);
		details.name = character;
		if (!details.base.empty())
			details.position = GetPlaceAbove(details.base);
		return details;
	}

	/**
	 * @brief Describes what is in a ship, to compare it. How damaged it is doesn't matter, because that changes all the time.
	 * @param items The items.
	 * @return A text for each of them, always in the same order.
	 */
	static std::vector<std::string> Describe(const std::vector<CharacterItem>& items)
	{
		std::vector<std::string> texts;
		texts.reserve(items.size());
		for (const auto& item : items)
			texts.push_back(std::format("{} {} {} {}", item.archetype, ToLower(item.hardpoint), item.count, item.isMission));
		std::ranges::sort(texts);
		return texts;
	}

	/**
	 * @brief Checks whether two ships are the same, and have the same in them.
	 * @param left The first character.
	 * @param right The second character.
	 * @return True if that is the case.
	 */
	static bool HaveSameShip(const CharacterDetails& left, const CharacterDetails& right)
	{
		return left.ship == right.ship && Describe(left.equipment) == Describe(right.equipment) && Describe(left.cargo) == Describe(right.cargo);
	}

	/**
	 * @brief Checks whether two characters are at the same place.
	 * @param left The first character.
	 * @param right The second character.
	 * @return True if that is the case.
	 */
	static bool AreAtSamePlace(const CharacterDetails& left, const CharacterDetails& right)
	{
		const auto isSame = [](const std::string& first, const std::string& second) {
			return _stricmp(first.c_str(), second.c_str()) == 0;
		};
		const bool isSamePosition = left.position.x == right.position.x && left.position.y == right.position.y && left.position.z == right.position.z;
		return isSame(left.base, right.base) && isSame(left.system, right.system) && (!left.base.empty() || isSamePosition);
	}

	/**
	 * @brief Writes where a character is.
	 * @param file The content of the file.
	 * @param details The character.
	 * @return An error if there is no such place.
	 */
	static cpp::result<void, Error> WritePlace(CharacterFile& file, const CharacterDetails& details)
	{
		if (details.base.empty())
		{
			const auto system = Hk::Client::GetSystemNickByID(CreateID(details.system.c_str()));
			if (system.has_error())
				return cpp::fail(system.error());
			file.Set("system", {ToNarrow(system.value())});
			file.Set("base", {});
			file.Set("pos", {std::format("{},{},{}", details.position.x, details.position.y, details.position.z)});
			file.Set("rotate", {"0,0,0"});
			return {};
		}

		const auto* base = Universe::get_base(CreateID(details.base.c_str()));
		if (!base)
			return cpp::fail(Error::InvalidBase);
		const auto system = Hk::Client::GetSystemNickByID(base->systemId);
		const auto nickname = Hk::Client::GetBaseNickByID(base->baseId);
		if (system.has_error() || nickname.has_error())
			return cpp::fail(Error::InvalidBase);

		// The server puts a character in space if there is a position
		file.Set("pos", {});
		file.Set("rotate", {});
		file.Set("system", {ToNarrow(system.value())});
		file.Set("base", {ToNarrow(nickname.value())});
		file.Set("last_base", {ToNarrow(nickname.value())});
		return {};
	}

	/**
	 * @brief Writes what is in the ship of a character. There is a second list of what they had at their last base, for the time after their death.
	 * @param file The content of the file.
	 * @param details The character.
	 */
	static void WriteItems(CharacterFile& file, const CharacterDetails& details)
	{
		std::vector<std::string> equipment;
		equipment.reserve(details.equipment.size());
		for (const auto& item : details.equipment)
			equipment.push_back(std::format("{}, {}, {}", item.archetype, item.hardpoint, item.health));
		std::vector<std::string> cargo;
		for (const auto& item : details.cargo)
		{
			const auto health = item.health == 1 ? "" : std::format("{}", item.health);
			cargo.push_back(std::format("{}, {}, {}, , {}", item.archetype, item.count, health, item.isMission ? 1 : 0));
		}
		for (const std::string list : {"", "base_"})
		{
			file.Set(list + "equip", equipment);
			file.Set(list + "cargo", cargo);
		}
	}

	/**
	 * @brief Writes another ship for a character. It is not damaged, and what is known about the parts of the old one goes.
	 * @param file The content of the file.
	 * @param details The character.
	 */
	static void WriteShip(CharacterFile& file, const CharacterDetails& details)
	{
		file.Set("ship_archetype", {std::to_string(details.ship)});
		file.Set("hull_status", {});
		file.Set("collision_group", {});
		file.Set("base_hull_status", {"1"});
		file.Set("base_collision_group", {});

		// The groups of weapons
		auto groups = file.GetAll("wg");
		std::erase_if(groups, [&details](const std::string& group) {
			const auto hardpoint = SplitValue(group, 2)[1];
			return std::ranges::none_of(
			    details.equipment, [&hardpoint](const CharacterItem& item) { return _stricmp(item.hardpoint.c_str(), hardpoint.c_str()) == 0; });
		});
		file.Set("wg", groups);
	}

	/**
	 * @brief Writes the reputations that are different.
	 * @param file The content of the file.
	 * @param before The reputations until now.
	 * @param after The reputations from now on.
	 */
	static void WriteReputation(CharacterFile& file, const std::map<std::string, float>& before, const std::map<std::string, float>& after)
	{
		auto lines = file.GetAll("house");
		for (const auto& [faction, value] : after)
		{
			if (const auto old = before.find(faction); old != before.end() && old->second == value)
				continue;

			const auto line = std::format("{}, {}", value, faction);
			const auto existing =
			    std::ranges::find_if(lines, [&faction](const std::string& text) { return _stricmp(SplitValue(text, 2)[1].c_str(), faction.c_str()) == 0; });
			if (existing == lines.end())
				lines.push_back(line);
			else
				*existing = line;
		}
		file.Set("house", lines);
	}

	/**
	 * @brief Checks whether the game knows everything that a character should have. Otherwise the server or the game of the player could crash.
	 * @param before The character until now. What is wrong with it already doesn't matter, so that something else can be changed.
	 * @param after The character as it should be.
	 * @return An error if something is wrong.
	 */
	static cpp::result<void, Error> Check(const CharacterDetails& before, const CharacterDetails& after)
	{
		if (HaveSameShip(before, after))
			return {};

		const auto* ship = Archetype::GetShip(after.ship);
		if (!ship)
			return cpp::fail(Error::InvalidShip);
		for (const auto* items : {&after.equipment, &after.cargo})
		{
			if (std::ranges::any_of(*items, [](const CharacterItem& item) { return !Archetype::GetEquipment(item.archetype) || item.count == 0; }))
				return cpp::fail(Error::InvalidGood);
		}
		const float volume = GetVolume(after.cargo);
		if (volume > ship->fHoldSize && (after.ship != before.ship || volume > GetVolume(before.cargo)))
			return cpp::fail(Error::NotEnoughRoom);
		return {};
	}

	/** @brief Saves what is different. */
	cpp::result<void, Error> Save(const CharacterDetails& before, const CharacterDetails& after)
	{
		if (after.credits == before.credits && AreAtSamePlace(before, after) && HaveSameShip(before, after) && after.reputation == before.reputation)
			return {}; // Nobody has to be kicked for this

		if (auto check = Check(before, after); check.has_error())
			return check;

		return Hk::Player::EditCharFile(before.name, [&](CharacterFile& file) -> cpp::result<void, Error> {
			if (after.credits != before.credits)
				file.Set("money", {std::to_string(after.credits)});
			if (!AreAtSamePlace(before, after))
			{
				if (auto result = WritePlace(file, after); result.has_error())
					return result;
			}
			if (!HaveSameShip(before, after))
			{
				if (!HaveSameShip(before, GetDetails(file)))
					return cpp::fail(Error::ChangedMeanwhile);
				if (after.ship != before.ship)
					WriteShip(file, after);
				WriteItems(file, after);
			}
			if (after.reputation != before.reputation)
				WriteReputation(file, before.reputation, after.reputation);
			return {};
		});
	}

	/** @brief Reads a character, changes it and saves it. */
	cpp::result<void, Error> Change(const std::wstring& character, const std::function<cpp::result<void, Error>(CharacterDetails&)>& change)
	{
		const auto before = Read(character);
		if (before.has_error())
			return cpp::fail(before.error());
		auto after = before.value();
		if (auto result = change(after); result.has_error())
			return result;
		return Save(before.value(), after);
	}

	/** @brief Finds the reputation of new characters. */
	std::map<std::string, float> GetFirstReputation()
	{
		return GetDetails(CharacterFile::Read("mpnewcharacter.fl")).reputation;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// What fits where
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

	/**
	 * @brief Finds all equipment of a class. If players can see names of such things, those without one are not made for them.
	 * @param type The class.
	 * @param lists The lists of the game.
	 * @return The archetypes.
	 */
	static std::vector<uint> GetAllOfClass(Archetype::AClassType type, const GameLists& lists)
	{
		std::vector<const GameListItem*> items;
		for (const auto& item : lists.Get(GameList::Equipment))
		{
			if (const auto* equipment = Archetype::GetEquipment(item.id); equipment && equipment->get_class_type() == type)
				items.push_back(&item);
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
	 * @param lists The lists of the game.
	 * @return The places, still empty.
	 */
	static std::vector<ShipSlot> GetHardpoints(const Archetype::Ship* ship, const GameLists& lists)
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
				auto slot =
				    std::ranges::find_if(slots, [&hardpoint](const ShipSlot& other) { return _stricmp(other.hardpoint.c_str(), hardpoint.value) == 0; });
				if (slot == slots.end())
					slot = slots.insert(slots.end(), {hardpoint.value});
				slot->kind = GetKind(type); // For a torpedo and a cruise disruptor, this is the torpedo
				slotsOfType[type].push_back(slot - slots.begin());
			}
		}

		std::map<size_t, std::vector<uint>> unusual; // what fits everywhere, which is only offered if there is nothing better
		for (const auto& item : lists.Get(GameList::Equipment))
		{
			const auto* equipment = Archetype::GetEquipment(item.id);
			// What isn't for sale is only for NPCs
			if (!equipment || !GoodList_get()->find_by_archetype(item.id))
				continue;
			const auto types = GetHardpointTypes(equipment);
			std::set<size_t> fitting;
			for (const int type : types)
				fitting.insert(slotsOfType[type].begin(), slotsOfType[type].end());
			for (const size_t index : fitting)
				(types.size() > 1 ? unusual[index] : slots[index].choices).push_back(item.id);
		}
		for (const auto& [index, choices] : unusual)
		{
			if (slots[index].choices.empty())
				slots[index].choices = choices;
		}
		std::ranges::sort(slots, [](const auto& left, const auto& right) { return _stricmp(left.hardpoint.c_str(), right.hardpoint.c_str()) < 0; });
		return slots;
	}

	/** @brief Finds everything that a ship can have, and where. */
	ShipLayout GetLayout(uint ship, const std::vector<CharacterItem>& equipment, const GameLists& lists)
	{
		const auto* archetype = Archetype::GetShip(ship);
		if (!archetype)
			return {ship};

		ShipLayout layout {ship, archetype->fHoldSize, GetHardpoints(archetype, lists)};
		std::map<Archetype::AClassType, std::vector<uint>> choices;

		// Engines, lights and so on have no list of hardpoints. So they can only be where the character has something, or where the ship has something when it
		// is sold.
		const auto place = [&](const CharacterItem& item, bool isMounted) {
			const auto* archetypeOfItem = Archetype::GetEquipment(item.archetype);
			const auto type = archetypeOfItem ? archetypeOfItem->get_class_type() : Archetype::ROOT;
			const auto kind = GetKind(type);
			const auto slot = std::ranges::find_if(layout.slots, [&](const ShipSlot& other) {
				const bool isSame = _stricmp(other.hardpoint.c_str(), item.hardpoint.c_str()) == 0 && (!item.hardpoint.empty() || other.kind == kind);
				return isSame && (!isMounted || !other.item.archetype);
			});
			if (slot != layout.slots.end())
			{
				if (isMounted)
					slot->item = item;
				return;
			}

			if (!choices.contains(type))
				choices[type] = GetAllOfClass(type, lists);
			layout.slots.push_back({item.hardpoint, kind, isMounted ? item : CharacterItem {}, choices[type]});
		};
		for (const auto& item : equipment)
			place(item, true);
		for (const auto& item : GetStandardEquipment(ship))
			place(item, false);
		return layout;
	}

	/** @brief Finds with which equipment a ship is sold. */
	std::vector<CharacterItem> GetStandardEquipment(uint ship)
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

	/** @brief Finds what can be in a cargo hold. */
	std::vector<CargoType> GetCargoTypes(const GameLists& lists)
	{
		std::vector<CargoType> types;
		for (const auto& item : lists.Get(GameList::Equipment))
		{
			const auto* equipment = Archetype::GetEquipment(item.id);
			if (const auto* good = GoodList_get()->find_by_archetype(item.id); equipment && good)
				types.push_back({item.id, equipment->fVolume, Hk::Player::IsCombinable(good)});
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
} // namespace CharacterEditor
