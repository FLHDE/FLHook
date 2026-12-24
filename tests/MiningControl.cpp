#include "Test.hpp"

// The field with gold is in tests/world/DATA/UNIVERSE/li01.ini, and what can be found in it in SOLAR/ASTEROIDS/ore.ini

/**
 * @brief Flies to a place, destroys a rock there and shoots the ore.
 * @param player The player.
 * @param x How far the place is from the middle of the field.
 * @param gun The gun.
 */
static void Mine(const Player& player, float x, const std::string& gun = "li_gun01_mark01")
{
	Hk::Player::RelocateClient(player.client, {x, 50000, 0}, EulerMatrix({0, 0, 0}));
	(void)player.Read();
	GetServer().MineAsteroid(CreateID("li01"), {x, 50000, 0}, 0, CreateID("commodity_gold"), 1, player.client);
	for (int i = 0; i < 4; i++)
		GetServer().SPMunitionCollision({CreateID((gun + "_ammo").c_str()), 0, 0, 1}, player.client);
}

/**
 * @brief Counts an item in the cargo hold.
 * @param player The player.
 * @param item The item.
 * @return How many there are.
 */
static int Count(const Player& player, const char* item)
{
	return Hk::Player::CountCargo(player.client, CreateID(item));
}

TEST_CASE("Mining Control: players find ore in a field")
{
	const LoadedPlugin plugin("mining_control", R"({"multiplier": 1000, "playerBonuses": [], "zoneBonuses": []})");
	const Player anna(L"Anna");
	anna.Launch();
	Mine(anna, 10000);
	CHECK(Count(anna, "commodity_gold") == 0);
	Mine(anna, 0);
	CHECK(Count(anna, "commodity_gold") == 50); // the hold is full
}

TEST_CASE("Mining Control: a field runs out")
{
	const LoadedPlugin plugin("mining_control",
	    R"({"multiplier": 1000, "playerBonuses": [], "zoneBonuses": [{"zone": "Zone_li01_ore", "replacementLoot": "commodity_diamonds", "maximumReserve": 20}]})");
	const Player anna(L"Anna");
	anna.Launch();
	Mine(anna, 0);
	CHECK(Count(anna, "commodity_gold") == 0);
	CHECK(Count(anna, "commodity_diamonds") == 20);
	Mine(anna, 0);
	CHECK(Count(anna, "commodity_diamonds") == 20);
}

TEST_CASE("Mining Control: players get more with the right gun, and can mine for others")
{
	const LoadedPlugin plugin("mining_control", R"({"multiplier": 0.001, "zoneBonuses": [], "playerBonuses": [
	    {"loot": "commodity_gold", "multiplier": 1000000, "faction": "", "ships": ["ge_fighter"], "equipment": [], "guns": ["li_gun01_mark02"]}]})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	Mine(anna, 0);
	CHECK(Count(anna, "commodity_gold") == 0);
	Mine(anna, 0, "li_gun01_mark02");
	CHECK(Count(anna, "commodity_gold") == 50);

	Hk::Player::RelocateClient(bob.client, {500, 50000, 0}, EulerMatrix({0, 0, 0}));
	(void)bob.Read();
	anna.Target(bob);
	Mine(anna, 0, "li_gun01_mark02");
	CHECK(Count(bob, "commodity_gold") == 50);
}
