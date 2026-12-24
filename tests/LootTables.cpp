#include "Test.hpp"

TEST_CASE("Loot Tables: destroyed ships leave something behind")
{
	const LoadedPlugin plugin("loot_tables",
	    R"({"tables": [{"triggerItem": "power", "fromPlayers": true, "rolls": 2, "drops": [{"item": "commodity_gold", "count": 3, "weight": 1}]},
			{"triggerItem": "li_gun01_mark01", "fromPlayers": true, "fromNpcs": true, "rolls": 1, "drops": [{"item": "commodity_diamonds", "count": 1, "weight": 1}]},
			{"triggerItem": "", "fromPlayers": false, "fromNpcs": true, "rolls": 1, "drops": [{"item": "commodity_food", "count": 5, "weight": 1}]}]})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	Wait(60);

	// Finds how much more there is than before, because the game leaves something behind as well
	const auto before = GetLoot();
	const auto count = [&](const char* item) {
		const uint id = CreateID(item);
		return GetLoot()[id] - (before.contains(id) ? before.at(id) : 0);
	};
	bob.Shoot(GetShip(anna), 1000);
	CHECK(count("commodity_gold") == 6);
	CHECK(count("commodity_food") == 0);

	bob.Shoot(CreateNpc("fc_x_grp"), 1000);
	CHECK(count("commodity_gold") == 6);
	CHECK(count("commodity_food") == 5);
	CHECK(count("commodity_diamonds") == 0); // none of the ships had the gun
}
