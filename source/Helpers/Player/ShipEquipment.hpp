#pragma once
#include "Global.hpp"
#include "Data/GameLists.hpp"

/** @brief Something in the ship of a character. */
struct CharacterItem
{
	uint archetype = 0;
	std::string hardpoint; // empty if it is inside of the ship
	uint count = 1;
	float health = 1;
	bool isMission = false;
};

/** @brief A place on a ship for equipment. */
struct ShipSlot
{
	std::string hardpoint; // empty if it is inside of the ship
	std::string kind;      // what belongs there, for example "Gun"
	CharacterItem item;    // which has no archetype if nothing is mounted
	std::vector<uint> choices;
};

/** @brief What a ship can have. */
struct ShipLayout
{
	uint ship = 0;
	float holdSize = 0;
	std::vector<ShipSlot> slots;
};

/** @brief Something that can be in a cargo hold. */
struct CargoType
{
	uint archetype = 0;
	float volume = 0;
	bool isCombinable = false; // whether many of them are one item, for example commodities
};

/** @brief Tells what fits on a ship and into its cargo hold. This is only for the thread of the game, except for AddCargo. */
namespace Hk::ShipEquipment
{
	/**
	 * @brief Finds everything that a ship can have, and where.
	 * @param ship The archetype of the ship.
	 * @param equipment What is mounted.
	 * @param lists The lists of the game.
	 * @return The places, which are none if there is no such ship.
	 */
	ShipLayout GetLayout(uint ship, const std::vector<CharacterItem>& equipment, const GameLists& lists);

	/**
	 * @brief Finds with which equipment a ship is sold.
	 * @param ship The archetype of the ship.
	 * @return The equipment.
	 */
	std::vector<CharacterItem> GetStandard(uint ship);

	/**
	 * @brief Finds how a good can be in a cargo hold.
	 * @param good The good, or null.
	 * @return How it can be there, or nothing if it is a ship or no good at all.
	 */
	std::optional<CargoType> GetCargoType(const GoodInfo* good);

	/**
	 * @brief Finds what can be in a cargo hold.
	 * @param lists The lists of the game.
	 * @return All goods apart from ships.
	 */
	std::vector<CargoType> GetCargoTypes(const GameLists& lists);

	/**
	 * @brief Puts something into a cargo hold, together with what is there already if that is possible.
	 * @param cargo What is in the hold.
	 * @param type What to add.
	 * @param count How many.
	 * @param isMission Whether it belongs to a mission. The same goods can't be there with and without a mission, so this counts for all of them.
	 */
	void AddCargo(std::vector<CharacterItem>& cargo, const CargoType& type, uint count, bool isMission);

	/**
	 * @brief Finds how much room some cargo needs.
	 * @param cargo The cargo.
	 * @return The volume.
	 */
	float GetVolume(const std::vector<CharacterItem>& cargo);
} // namespace Hk::ShipEquipment
