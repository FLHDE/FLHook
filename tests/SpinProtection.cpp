#include "Test.hpp"

/**
 * @brief Pushes a ship, and finds how fast it still is after a while.
 * @param shipType The nickname of the ship.
 * @param other A small ship that hits it on the way, or null if nothing happens.
 * @return The speed.
 */
static float GetSpeedLater(const char* shipType, const Player* other)
{
	const uint ship = CreateNpc("fc_x_grp", shipType);
	pub::SpaceObj::AddImpulse(ship, {300000, 0, 0}, {0, 0, 0});
	Wait(1);
	if (other)
		GetServer().SPObjCollision({ship, 1, GetShip(*other), 1, 0}, other->client);
	Wait(1);
	const float speed = Hk::Solar::GetMotion(ship).value().first.x;
	pub::SpaceObj::Destroy(ship, DestroyType::VANISH);
	return speed;
}

TEST_CASE("Spin Protection: large ships are pushed back when a small one hits them")
{
	const LoadedPlugin plugin("spin_protection", R"({"minimumMass": 200, "strength": 1})");
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(GetSpeedLater("ge_fighter", &anna) == doctest::Approx(GetSpeedLater("ge_fighter", nullptr))); // this one is not large
	const float speed = GetSpeedLater("li_elite", nullptr);
	CHECK(speed > 1);
	// The push is as strong as the one of the small ship, which has a third of the mass
	CHECK(GetSpeedLater("li_elite", &anna) == doctest::Approx(speed * 2 / 3));
}
