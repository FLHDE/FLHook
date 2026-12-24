#include "Test.hpp"

/**
 * @brief Creates the settings.
 * @param areEnforced Whether players can't buy something without what they need for it.
 * @return The settings.
 */
static std::string GetSettings(bool areEnforced)
{
	return std::format(R"({{"unbuyableItems": ["commodity_food"], "itemRequirements": {{"commodity_gold": ["engine_red"], "power": ["engine"]}},
		"shipRequirements": {{"ge_fighter": ["engine_red"]}}, "enforceRequirements": {}, "itemMessage": "No item for you",
		"shipMessage": "No ship for you", "boundItems": ["commodity_diamonds"], "boundMessage": "This is yours"}})",
	    areEnforced);
}

TEST_CASE("Purchase Restrictions: some items can only be bought with others")
{
	const LoadedPlugin plugin("purchase_restrictions", GetSettings(true));
	const Player anna(L"Anna");
	CHECK(anna.Buy("commodity_food", 1) == Lines {L"No item for you"});
	CHECK(anna.Buy("commodity_gold", 1) == Lines {L"No item for you"});
	CHECK(anna.Buy("ge_fighter_package", 1) == Lines {L"No ship for you"});
	CHECK(anna.Buy("power", 1).empty()); // the ship has the right engine

	plugin.ChangeSettings(GetSettings(false));
	CHECK(anna.Buy("commodity_gold", 1).empty());
	CHECK(anna.Buy("commodity_food", 1) == Lines {L"No item for you"});
}

TEST_CASE("Purchase Restrictions: players can't drop what belongs to them")
{
	const LoadedPlugin plugin("purchase_restrictions", GetSettings(true));
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_diamonds 2");
	RunAsAdmin(L"addcargo Anna commodity_gold 2");
	anna.Launch();
	const auto drop = [&](const char* item) {
		int space = 0;
		const auto cargo = Hk::Player::EnumCargo(anna.client, space).value();
		const auto slot = std::ranges::find(cargo, CreateID(item), &CARGO_INFO::iArchId);
		REQUIRE(slot != cargo.end());
		(void)anna.Read();
		GetServer().JettisonCargo(anna.client, {GetShip(anna), slot->iId, 1});
		return anna.Read();
	};
	CHECK(drop("commodity_diamonds") == Lines {L"This is yours"});
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_diamonds")) == 2);
	CHECK(drop("commodity_gold").empty());
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_gold")) == 1);
}
