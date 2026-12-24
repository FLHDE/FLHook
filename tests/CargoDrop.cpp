#include "Test.hpp"

/**
 * @brief Finds what floats in space.
 * @return How many there are of each item.
 */
static std::map<uint, uint> GetLoot()
{
	std::map<uint, uint> loot;
	for (auto* object = CObject::FindFirst(CObject::CLOOT_OBJECT); object; object = CObject::FindNext())
	{
		const auto* container = reinterpret_cast<const CLoot*>(object);
		loot[container->contents_arch()->iArchId] += container->get_units();
	}
	return loot;
}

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

	auto expected = GetLoot();
	bob.Shoot(GetShip(anna), 1000);
	expected[CreateID("commodity_gold")] += 7;
	expected[CreateID("commodity_diamonds")] += 3;
	expected[CreateID("commodity_scrap_metal")] += 5; // the ship has a mass of 100
	CHECK(GetLoot() == expected);
}

TEST_CASE("Cargo Drop: players who go to the list of characters in a fight lose their cargo and their ship")
{
	const LoadedPlugin plugin("cargo_drop", R"({"disconnecting": {"report": true, "dropCargo": true, "kill": true}})");
	auto& delay = FLHookConfig::i()->general.antiF1;
	const auto before = delay;
	delay = 5000;
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"addcargo Anna commodity_gold 10");
	anna.Launch();
	bob.Launch();
	(void)bob.Read();
	anna.SendPosition();

	auto expected = GetLoot();
	anna.GoToCharacterList();
	Wait(2);
	expected[CreateID("commodity_gold")] += 10;
	CHECK(GetLoot() == expected);
	CHECK(bob.Read().front() == L"Anna is attempting to engage cloaking device");
	CHECK(GetShip(anna) == 0);
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_gold")) == 0);
	delay = before;
}
