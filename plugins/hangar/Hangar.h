#pragma once

#include <FLHook.hpp>

namespace Plugins::Hangar
{
	//! Who can take a ship that is in a hangar
	enum class Owner
	{
		Account,   // all characters of the player
		Character, // only the one who has stored it
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/hangar.json"; }
		Owner owner = Owner::Account;
		uint maximumShips = 5;
		uint cost = 10'000;
		std::vector<std::string> blockedBases = {"intro1_base"};
		std::string replacementShip = "ge_fighter";
		std::string replacementLoadout = "MP_ge_fighter";
	};

	//! A ship that is in a hangar, or that a player gets instead of it
	struct Ship
	{
		int64 id = 0;
		uint base = 0;
		uint archetype = 0;
		EquipDescVector equipment;
		std::string weaponGroups;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		std::vector<uint> blockedBases;
		SQLite::Database sql = SqlHelpers::Create("hangar.sqlite");
	};
	extern const std::unique_ptr<Global> global;

	// Sql.cpp
	void CreateSqlTable();
	//! All ships that this player can take, at all bases
	std::vector<Ship> GetShips(ClientId client);
	//! Puts one ship into the hangar and removes another one, or does nothing if this fails. Both are optional.
	void ChangeShips(ClientId client, const Ship* stored, const Ship* taken);
	//! The ships of a character stay in its hangar if it is renamed or moved to another account.
	void MoveCharacter(CAccount* const& oldAccount, const std::wstring& oldName, CAccount* const& newAccount, const std::wstring& newName);
} // namespace Plugins::Hangar
