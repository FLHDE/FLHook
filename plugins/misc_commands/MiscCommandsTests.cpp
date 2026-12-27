#include "Test.hpp"

TEST_CASE("Misc Commands: players find out things about their ship")
{
	const LoadedPlugin plugin("misc_commands");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/pos") == Lines {L"You have to be in space."});
	CHECK(anna.Say(L"/value") == Lines {L"Your ship is worth 2,130 credits."});
	RunAsAdmin(L"addcargo Anna commodity_gold 2");
	CHECK(anna.Say(L"/value") == Lines {L"Your ship is worth 2,330 credits."});

	anna.Launch();
	Hk::Player::RelocateClient(anna.client, {5000, 0, -300}, EulerMatrix({0, 0, 0}));
	CHECK(anna.Say(L"/pos") == Lines {L"Position 5000 0 -300, orientation 0 0 0"});
}

TEST_CASE("Misc Commands: ships that are stuck are moved")
{
	const LoadedPlugin plugin("misc_commands", R"({"stuckMessage": "%player is towed"})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	(void)bob.Read();
	const auto before = Hk::Solar::GetLocation(GetShip(anna), IdType::Ship).value().first;
	CHECK(anna.Say(L"/stuck") == Lines {L"Anna is towed"});
	CHECK(bob.Read() == Lines {L"Anna is towed"});
	const auto after = Hk::Solar::GetLocation(GetShip(anna), IdType::Ship).value().first;
	CHECK(after.x == before.x + 15);
}

TEST_CASE("Misc Commands: players can leave their faction")
{
	const LoadedPlugin plugin("misc_commands", R"({"dropRepCost": 300})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/droprep") == Lines {L"You don't belong to a faction."});
	CHECK(GetCash(anna) == 1000);

	int reputation = 0;
	pub::Player::GetRep(anna.client, reputation);
	uint navy = 0;
	pub::Reputation::GetReputationGroup(navy, "li_n_grp");
	pub::Reputation::SetReputation(reputation, navy, 0.9f);
	pub::Reputation::SetAffiliation(reputation, navy);
	CHECK(anna.Say(L"/droprep") == Lines {L"Your reputation is lowered. Log out for this to take effect."});
	CHECK(Hk::Player::GetRep(anna.client, L"li_n_grp").value() == doctest::Approx(0.599f));
	CHECK(GetCash(anna) == 700);
}

TEST_CASE("Misc Commands: players nearby see dice and coins")
{
	const LoadedPlugin plugin("misc_commands", R"({"diceMessage": "%player: %number of %max", "coinMessage": "%player: %result"})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	(void)bob.Read();
	anna.Say(L"/dice 2");
	const auto dice = bob.Read().back();
	CHECK((dice == L"Anna: 1 of 2" || dice == L"Anna: 2 of 2"));
	anna.Say(L"/dice");
	CHECK(bob.Read().back().ends_with(L" of 6"));
	anna.Say(L"/coin");
	const auto coin = bob.Read().back();
	CHECK((coin == L"Anna: heads" || coin == L"Anna: tails"));
}

TEST_CASE("Misc Commands: admins can destroy all ships near them")
{
	const LoadedPlugin plugin("misc_commands");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"setadmin Anna superadmin");
	CHECK(anna.Say(L".smiteall") == Lines {L"You have to be in space."});
	anna.Launch();
	bob.Launch();
	CHECK(anna.Say(L".smiteall") == Lines {L"Took down the shields of 1 player."});
	CHECK(bob.Say(L"/shields") == Lines {L"Your shields are on."}); // they were off
	CHECK(GetShip(bob) != 0);
	CHECK(anna.Say(L".smiteall die") == Lines {L"Destroyed the ships of 1 player."});
	Wait(1);
	CHECK(GetShip(bob) == 0);
	CHECK(GetShip(anna) != 0);
}
