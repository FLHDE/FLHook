#include "Test.hpp"

TEST_CASE("Repair Guns: hits repair a ship")
{
	(void)TakeConsole();
	const LoadedPlugin plugin("repair_guns", R"({"guns": {"co_repair_turret01": 125, "power": 5}})");
	CHECK(std::ranges::any_of(TakeConsole(), [](const auto& line) { return line.ends_with("power is not a gun"); }));
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	const uint ship = GetShip(bob);
	pub::SpaceObj::SetRelativeHealth(ship, 0.8f);

	const auto hit = [&](const char* ammo) {
		GetServer().SPMunitionCollision({CreateID(ammo), 0, ship, 1}, anna.client);
	};
	hit("co_repair_turret01_ammo");
	CHECK(GetHull(ship) == 925);
	hit("co_repair_turret01_ammo");
	CHECK(GetHull(ship) == 1000);
	hit("li_gun01_mark01_ammo");
	CHECK(GetHull(ship) < 1000);
}
