#pragma once
#include "Global.hpp"
#include "Features/ShipEquipment.hpp"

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
 * @brief Changes characters, whether they are online or not. The window and the admin commands for characters who are offline use it. This is only for the
 * thread of the game.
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
} // namespace CharacterEditor
