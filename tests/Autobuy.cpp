#include "Test.hpp"

/**
 * @brief Counts the nanobots of a player.
 * @param player The player.
 * @return The number.
 */
static int CountNanobots(const Player& player)
{
	return Hk::Player::CountCargo(player.client, CreateID("ge_s_repair_01"));
}

/**
 * @brief Lets a player get to the base with a damaged ship. For the plugin it is the same as docking.
 * @param player The player.
 * @param character The character that the player selects.
 * @return What the player can read then.
 */
static Lines Arrive(const Player& player, const std::wstring& character)
{
	player.GoToCharacterList();
	Players[player.client].fRelativeHealth = 0.5f;
	player.Select(character);
	return player.Read();
}

TEST_CASE("Autobuy: a player gets what they have chosen")
{
	const LoadedPlugin plugin("autobuy");
	const Player anna(L"Anna");
	anna.GoToCharacterList();
	anna.CreateCharacter(L"Anna2");
	anna.Select(L"Anna");
	(void)anna.Read();
	RunAsAdmin(L"setcash Anna 5000");
	CHECK(anna.Say(L"/autobuy") ==
	    Lines {L"Missiles: Off",
	        L"Mines: Off",
	        L"Shells: Off",
	        L"Torpedos: Off",
	        L"Cruise Disruptors: Off",
	        L"Countermeasures: Off",
	        L"Nanobots/Shield Batteries: Off",
	        L"Repairs: Off"});
	CHECK(anna.Say(L"/autobuy bb on")[6] == L"Nanobots/Shield Batteries: On");
	CHECK(anna.Say(L"/autobuy repairs on")[7] == L"Repairs: On");

	// Another character of the same player has its own choice
	CHECK(Arrive(anna, L"Anna2").size() == 1); // the welcome message
	CHECK(CountNanobots(anna) == 0);

	CHECK(Arrive(anna, L"Anna").back() == L"Autobuy: bought 10 Nanobots for 500 credits.");
	CHECK(CountNanobots(anna) == 10);
	CHECK(Players[anna.client].fRelativeHealth == 1.0f);
}
