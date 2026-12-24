#include "Test.hpp"

TEST_CASE("Death Penalty: a player who dies pays, and the killer gets a part of it")
{
	const LoadedPlugin plugin("death_penalty", R"({"penalty": 10, "killerShare": 50, "shipPenalties": {}})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"setcash Anna 100000");
	(void)anna.Read();
	anna.Launch();
	bob.Launch();
	CHECK(anna.Read() == Lines {L"Notice: the death penalty for your ship will be 10,113 credits. Type /dp for more information."});
	Wait(60);
	(void)bob.Read();

	bob.Shoot(GetShip(anna), 1000);
	CHECK(anna.Read() == Lines {L"Death penalty: charged 10,113 credits.", L"Death: Anna was killed by Bob (Gun)"});
	CHECK(bob.Read() == Lines {L"Death penalty: given 5,056 credits from Anna's death penalty.", L"Death: Anna was killed by Bob (Gun)"});
	CHECK(GetCash(anna) == 100000 - 10113);
	CHECK(GetCash(bob) == 1000 + 5056);
}

TEST_CASE("Death Penalty: some systems cost nothing")
{
	const LoadedPlugin plugin("death_penalty", R"({"penalty": 10, "excludedSystems": ["li01"], "shipPenalties": {}})");
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(anna.Read() == Lines {});

	RunAsAdmin(L"kill Anna");
	CHECK(GetCash(anna) == 1000);
}

TEST_CASE("Death Penalty: a player who switches the notices off does not get them after the next login either")
{
	const LoadedPlugin plugin("death_penalty", R"({"penalty": 10, "shipPenalties": {}})");
	Player anna(L"Anna");
	CHECK(anna.Say(L"/dp off") == Lines {L"Death penalty notices disabled."});

	anna.Leave();
	anna.ComeBack();
	anna.Select(L"Anna");
	(void)anna.Read();
	anna.Launch();
	CHECK(anna.Read() == Lines {});
}
