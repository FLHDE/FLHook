#pragma once
#include "Global.hpp"
#include "Helpers/Player/ShipEquipment.hpp"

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

/**
 * @brief Changes characters in their files. The window uses it, and the functions of Hk::Player for characters who are offline. This is only for the thread of
 * the game.
 */
namespace Hk::CharacterEditor
{
	/**
	 * @brief Reads a character. If the player is online, the server saves the character first.
	 * @param player The player, as client ID or name of the character.
	 * @return The character, or an error.
	 */
	cpp::result<CharacterDetails, Error> Read(const PlayerRef& player);

	/**
	 * @brief Saves what is different. All else stays as it is in the file at that moment. If somebody is on the account, they are kicked first.
	 * @param before The character, as Read has returned it.
	 * @param after The character as it should be.
	 * @return An error if nothing was saved.
	 */
	cpp::result<void, Error> Save(const CharacterDetails& before, const CharacterDetails& after);

	/**
	 * @brief Reads a character, changes it and saves it. If somebody is on the account, they are kicked first.
	 * @param player The player, as client ID or name of the character.
	 * @param change Changes the character.
	 * @return An error if it did not work.
	 */
	cpp::result<void, Error> Change(const PlayerRef& player, const std::function<void(CharacterDetails&)>& change);

	/**
	 * @brief Finds the reputation of new characters.
	 * @return The reputation with the factions, which are none if mpnewcharacter.fl can't be read.
	 */
	std::map<std::string, float> GetFirstReputation();
} // namespace Hk::CharacterEditor
