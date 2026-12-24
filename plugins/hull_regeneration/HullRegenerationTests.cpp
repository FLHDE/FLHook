#include "Test.hpp"

TEST_CASE("Hull Regeneration: ships with some equipment repair themselves")
{
	const LoadedPlugin plugin("hull_regeneration", R"({"equipment": {"power": {"lightFighters": 1}}, "npcShips": {}, "stations": {}})");
	const Player anna(L"Anna");
	anna.Launch();
	pub::SpaceObj::SetRelativeHealth(GetShip(anna), 0.95f);
	Wait(3);
	const float hull = GetHull(GetShip(anna));
	CHECK(hull >= 970);
	CHECK(hull < 1000);
	Wait(10);
	CHECK(GetHull(GetShip(anna)) == 1000);

	plugin.ChangeSettings(R"({"equipment": {"li_gun01_mark01": {}}})");
	pub::SpaceObj::SetRelativeHealth(GetShip(anna), 0.5f);
	Wait(3);
	CHECK(GetHull(GetShip(anna)) == 500); // the ship does not have this
}

TEST_CASE("Hull Regeneration: some NPCs repair themselves after they were hit")
{
	const LoadedPlugin plugin("hull_regeneration", R"({"equipment": {}, "npcShips": {"ge_fighter": 1}, "stations": {}})");
	const Player anna(L"Anna");
	anna.Launch();
	const uint fighter = CreateNpc("fc_x_grp");
	const uint elite = CreateNpc("fc_x_grp", "li_elite");
	Wait(60);
	for (const uint ship : {fighter, elite})
	{
		anna.Shoot(ship, 100);
		pub::SpaceObj::SetRelativeHealth(ship, 0.9f); // Shoot only writes the damage down
	}
	Wait(3);
	CHECK(GetHull(fighter) >= 920);
	CHECK(GetHull(elite) == 900);
	pub::SpaceObj::Destroy(fighter, DestroyType::VANISH);
	pub::SpaceObj::Destroy(elite, DestroyType::VANISH);
}
