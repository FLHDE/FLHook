#include "Test.hpp"

constexpr auto SETTINGS = R"({"recipes": {
	"commodity_gold": {"parts": {"commodity_food": 2, "commodity_diamonds": 1}, "amount": 3},
	"commodity_optronics": {"parts": {"commodity_food": 1}, "amount": 60},
	"commodity_super_alloys": {"parts": {}, "amount": 1},
	"commodity_mox_fuel": {"parts": {"no_such_item": 1}, "amount": 1}
}})";

/**
 * @brief Counts how many of a good are in the cargo hold.
 * @param player The player.
 * @param good The nickname of the good.
 * @return The number.
 */
static int Count(const Player& player, const std::string& good)
{
	return Hk::Player::CountCargo(player.client, CreateID(good.c_str()));
}

TEST_CASE("Crafting: players can make an item from its parts")
{
	const LoadedPlugin plugin("crafting", SETTINGS);
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_food 5");
	RunAsAdmin(L"addcargo Anna commodity_diamonds 5");
	CHECK(anna.Say(L"/craft") ==
	    Lines {L"1) 3 Gold from 1 Diamonds, 2 Food. You can make this 2 times.", L"2) 60 Optronics from 1 Food. You can make this 5 times."});

	CHECK(anna.Say(L"/craft 1 2") == Lines {L"You have made 6 Gold."});
	CHECK(Count(anna, "commodity_gold") == 6);
	CHECK(Count(anna, "commodity_food") == 1);
	CHECK(Count(anna, "commodity_diamonds") == 3);

	CHECK(anna.Say(L"/craft 1") == Lines {L"You don't have the parts for this. You can make it 0 times."});
	CHECK(anna.Say(L"/craft 2") == Lines {L"There is not enough space in your cargo hold."});
	CHECK(anna.Say(L"/craft 3") == Lines {L"There is no such item. Type /craft to see what you can make."});
	CHECK(anna.Say(L"/craft 2 4000000000") == Lines {L"You don't have the parts for this. You can make it 1 times."});
	CHECK(Count(anna, "commodity_food") == 1);
}
