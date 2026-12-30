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

/** @brief What can be changed about a character. */
struct CharacterDetails
{
	std::wstring name;
	uint credits = 0;
	std::string system; // the nickname, like that of the base
	std::string base;   // empty if the character is in space
	Vector position {}; // if the character is on a base, a place near it
	uint ship = 0;
	std::vector<CharacterItem> equipment;
	std::vector<CharacterItem> cargo;
	std::map<std::string, float> reputation; // with the nicknames of the factions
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

/**
 * @brief Changes characters, whether they are online or not. The window and the admin commands for characters who are offline use it. This is only for the
 * thread of the game, except for AddCargo.
 */
namespace CharacterEditor
{
	/**
	 * @brief Checks whether somebody plays with a character right now. The game only knows these characters, the others only have a file.
	 * @param character The name of the character.
	 * @return True if that is the case.
	 */
	bool IsOnline(const std::wstring& character);

	/**
	 * @brief Reads a character. If the player is online, the server saves the character first.
	 * @param character The name of the character.
	 * @return The character, or an error.
	 */
	cpp::result<CharacterDetails, Error> Read(const std::wstring& character);

	/**
	 * @brief Saves what is different. All else stays as it is in the file at that moment. If somebody is on the account, they are kicked first.
	 * @param before The character, as Read has returned it.
	 * @param after The character as it should be.
	 * @return An error if nothing was saved.
	 */
	cpp::result<void, Error> Save(const CharacterDetails& before, const CharacterDetails& after);

	/**
	 * @brief Reads a character, changes it and saves it.
	 * @param character The name of the character.
	 * @param change Changes the character. If it returns an error, nothing is saved.
	 * @return An error if it did not work.
	 */
	cpp::result<void, Error> Change(const std::wstring& character, const std::function<cpp::result<void, Error>(CharacterDetails&)>& change);

	/**
	 * @brief Finds the reputation of new characters.
	 * @return The reputation with the factions, which are none if mpnewcharacter.fl can't be read.
	 */
	std::map<std::string, float> GetFirstReputation();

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
	std::vector<CharacterItem> GetStandardEquipment(uint ship);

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
} // namespace CharacterEditor
