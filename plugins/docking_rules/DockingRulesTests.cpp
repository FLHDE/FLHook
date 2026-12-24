#include "Test.hpp"

constexpr auto SETTINGS = R"({"rules": [
	{"bases": ["li01_02_base"], "tags": ["[LN]"], "message": "Only for the Liberty Navy."},
	{"gatesAndHoles": ["li01_to_li03_hole"], "item": "commodity_h_fuel", "itemUse": "Pay", "amount": 5, "message": "You need %amount %item."}
]})";

const std::wstring ALLOWED = L"Traffic control alert: Anna has requested to dock";

/**
 * @brief Counts the fuel in the cargo hold.
 * @param player The player.
 * @return The number.
 */
static int CountFuel(const Player& player)
{
	return Hk::Player::CountCargo(player.client, CreateID("commodity_h_fuel"));
}

TEST_CASE("Docking Rules: only players with the tag can dock")
{
	const LoadedPlugin plugin("docking_rules", SETTINGS);
	const Player anna(L"Anna");
	const Player bob(L"[LN]Bob");
	anna.Launch();
	bob.Launch();

	CHECK(anna.AskToDock("li01_02") == Lines {L"Only for the Liberty Navy."});
	CHECK(anna.AskToDock("li01_01") == Lines {ALLOWED});
	CHECK(bob.AskToDock("li01_02") == Lines {L"Traffic control alert: [LN]Bob has requested to dock"});
}

TEST_CASE("Docking Rules: a toll is paid once, and returned if the player does not dock")
{
	const LoadedPlugin plugin("docking_rules", SETTINGS);
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(anna.AskToDock("li01_to_li03_hole") == Lines {L"You need 5 H-Fuel."});

	Hk::Player::AddCargo(anna.client, CreateID("commodity_h_fuel"), 7, false);
	CHECK(anna.AskToDock("li01_to_li03_hole") == Lines {L"You have paid 5 H-Fuel.", ALLOWED});
	CHECK(CountFuel(anna) == 2);
	CHECK(anna.AskToDock("li01_to_li03_hole") == Lines {ALLOWED});
	CHECK(CountFuel(anna) == 2);

	CHECK(anna.CancelDocking() == Lines {L"You got your 5 H-Fuel back."});
	CHECK(CountFuel(anna) == 7);
	CHECK(anna.CancelDocking().empty());
	CHECK(CountFuel(anna) == 7);
}
