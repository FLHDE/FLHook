#include "Test.hpp"

constexpr auto SETTINGS = R"({"drives": {"power": {"fuel": "commodity_h_fuel", "fuelAmount": 2, "chargeTime": 5, "cooldown": 5, "range": 100000,
	"usesGates": true}}, "blockedSystems": ["li03"], "minimumHull": 50, "chargingMessage": "%player is charging"})";

/**
 * @brief Finds how far in the east a ship is.
 * @param player The player.
 * @return The first number of the position.
 */
static float GetX(const Player& player)
{
	return Hk::Solar::GetLocation(GetShip(player), IdType::Ship).value().first.x;
}

TEST_CASE("Jump Drive: ships can jump to a position")
{
	const LoadedPlugin plugin("jump_drive", SETTINGS);
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	CHECK(anna.Say(L"/jump 5000 0 0") == Lines {L"You have to be in space to jump."});
	RunAsAdmin(L"addcargo Anna commodity_h_fuel 3");
	anna.Launch();
	bob.Launch();

	CHECK(anna.Say(L"/jump") == Lines {L"Select a target, or type the position, for example /jump 10000 0 -25000"});
	CHECK(anna.Say(L"/jump 5000 0") == Lines {L"A position needs three numbers, for example /jump 10000 0 -25000"});
	CHECK(anna.Say(L"/jump 200000 0 0") == Lines {L"This is too far away. The range of your jump drive is 100K."});
	(void)bob.Read();
	CHECK(anna.Say(L"/jump 5000 0 0") == Lines {L"Your jump drive needs 5 seconds to charge. Type /jump to stop it.", L"Anna is charging"});
	CHECK(bob.Read() == Lines {L"Anna is charging"});
	CHECK(anna.Say(L"/jump") == Lines {L"The jump drive is off."});
	Wait(7);
	CHECK(GetX(anna) != 5000);

	anna.Say(L"/jump 5000 0 0");
	Wait(6);
	(void)anna.Read();
	CHECK(GetX(anna) == 5000);
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_h_fuel")) == 1);
	CHECK(anna.Say(L"/jump 0 0 0").front().starts_with(L"Your jump drive is ready again in "));
	Wait(7);
	CHECK(anna.Read() == Lines {L"Your jump drive is ready again."});
	CHECK(anna.Say(L"/jump 0 0 0").front().starts_with(L"You need 2 "));
}

TEST_CASE("Jump Drive: some things stop a jump")
{
	const LoadedPlugin plugin("jump_drive", SETTINGS);
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_h_fuel 3");
	anna.Launch();
	SUBCASE("the ship is damaged too much")
	{
		pub::SpaceObj::SetRelativeHealth(GetShip(anna), 0.4f);
		CHECK(anna.Say(L"/jump 5000 0 0") == Lines {L"Your ship is too damaged to jump."});
	}
	SUBCASE("the fuel is gone when the drive is ready")
	{
		anna.Say(L"/jump 5000 0 0");
		Hk::Player::TakeCargo(anna.client, CreateID("commodity_h_fuel"), 3);
		Wait(7);
		CHECK(anna.Read().back().starts_with(L"You need 2 "));
		CHECK(GetX(anna) != 5000);
	}
	SUBCASE("the ship has no jump drive")
	{
		plugin.ChangeSettings(R"({"drives": {"li_gun01_mark01": {}}})");
		CHECK(anna.Say(L"/jump 5000 0 0") == Lines {L"Your ship has no jump drive."});
	}
}

TEST_CASE("Jump Drive: ships can jump to their target")
{
	const LoadedPlugin plugin("jump_drive", SETTINGS);
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_h_fuel 3");
	anna.Launch();
	anna.Target(CreateID("li01_02"));
	anna.Say(L"/jump");
	Wait(6);
	(void)anna.Read();
	// The ship arrives 1 km before the station, which is at 20000 and has a radius
	CHECK(GetX(anna) < 19000);
	CHECK(GetX(anna) > 18000);
}
