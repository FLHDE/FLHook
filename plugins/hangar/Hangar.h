#pragma once

#include <FLHook.hpp>

namespace Plugins::Hangar
{
	/** @brief Who can take a ship that is in a hangar. */
	enum class Owner
	{
		Account,   // all characters of the player
		Character, // only the one who has stored it
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/hangar.json"; }

		Owner owner = Owner::Account;
		SETTING(owner,
		    "Whether all characters of an account share their ships, or only the character who has stored a ship can take it. Ships are not lost if you change "
		    "this.");

		uint maximumShips = 5;
		SETTING(maximumShips, "How many ships a player can have in the hangars of all bases together.", Min(1));

		uint cost = 10'000;
		SETTING(cost, "What it costs to store a ship, in credits. This should not be less than the ship below is worth, because players can sell that one.");

		std::vector<std::string> blockedBases = {"intro1_base"};
		SETTING(blockedBases, "There is no hangar at these bases.", Pick(GameList::Bases));

		std::string replacementShip = "ge_fighter";
		SETTING(replacementShip,
		    "Nobody can be without a ship, so players get this one when they store theirs. They lose it when they take a ship from the hangar.",
		    Pick(GameList::Ships));

		std::string replacementLoadout = "MP_ge_fighter";
		SETTING(replacementLoadout, "The equipment of that ship.", Pick(GameList::Loadouts));
	};

	/** @brief A ship that is in a hangar, or that a player gets instead of it. */
	struct Ship
	{
		int64 id = 0;
		uint base = 0;
		uint archetype = 0;
		EquipDescVector equipment;
		std::string weaponGroups;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		std::vector<uint> blockedBases;
		SQLite::Database sql = SqlHelpers::Create("hangar.sqlite");
	};
	extern const std::unique_ptr<Global> global;

	// Sql.cpp

	/** @brief Creates the table for the ships if there is none yet. */
	void CreateSqlTable();

	/**
	 * @brief Finds all ships that a player can take, at all bases.
	 * @param client The player.
	 * @return The ships.
	 */
	std::vector<Ship> GetShips(ClientId client);

	/**
	 * @brief Puts one ship into the hangar and removes another one, or does nothing if this fails.
	 * @param client The player.
	 * @param stored The ship that is stored, or null.
	 * @param taken The ship that is taken, or null.
	 */
	void ChangeShips(ClientId client, const Ship* stored, const Ship* taken);

	/**
	 * @brief Called when a character is renamed or moved to another account. Its ships stay in its hangar.
	 * @param oldAccount The account that the character was on.
	 * @param oldName The name that the character had.
	 * @param newAccount The account that the character is on now.
	 * @param newName The name that the character has now.
	 */
	void MoveCharacter(CAccount* const& oldAccount, const std::wstring& oldName, CAccount* const& newAccount, const std::wstring& newName);
} // namespace Plugins::Hangar
