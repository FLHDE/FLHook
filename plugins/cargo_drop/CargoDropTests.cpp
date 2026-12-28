#include "Test.hpp"

TEST_CASE("Cargo Drop: destroyed ships leave their cargo and some parts behind")
{
	const LoadedPlugin plugin("cargo_drop",
	    R"({"death": {"dropCargo": true, "maximumCount": 7, "dropShipParts": true, "partsPerMass": 0.05, "shipParts": ["commodity_scrap_metal"]},
			"neverDropped": ["commodity_food"]})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"addcargo Anna commodity_gold 10");
	RunAsAdmin(L"addcargo Anna commodity_food 5");
	RunAsAdmin(L"addcargo Anna commodity_diamonds 3");
	anna.Launch();
	bob.Launch();
	Wait(60);

	const NewLoot loot;
	bob.Shoot(GetShip(anna), 1000);
	CHECK(loot.Count() ==
	    std::map<uint, uint> {
	        {CreateID("commodity_gold"), 7},
	        {CreateID("commodity_diamonds"), 3},
	        {CreateID("commodity_scrap_metal"), 5}, // the ship has a mass of 100
	    });
}

TEST_CASE("Cargo Drop: players who go to the list of characters in a fight lose their cargo and their ship")
{
	const LoadedPlugin plugin("cargo_drop", R"({"disconnecting": {"report": true, "dropCargo": true, "kill": true}})");
	auto& delay = FLHookConfig::Get()->general.antiF1;
	const auto before = delay;
	delay = 5000;
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"addcargo Anna commodity_gold 10");
	anna.Launch();
	bob.Launch();
	(void)bob.Read();
	anna.SendPosition();

	const NewLoot loot;
	anna.GoToCharacterList();
	Wait(2);
	CHECK(loot.Count() == std::map<uint, uint> {{CreateID("commodity_gold"), 10}});
	CHECK(bob.Read().front() == L"Anna is attempting to engage cloaking device");
	CHECK(GetShip(anna) == 0);
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_gold")) == 0);
	delay = before;
}
