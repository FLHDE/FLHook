#include "Test.hpp"

TEST_CASE("Dynamic Missions: a mission runs until it is over")
{
	const LoadedPlugin plugin("dynamic_missions", R"({"showTriggers": true})");
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(RunAsAdmin(L"endmission") == Lines {L"No mission is running."});
	CHECK(RunAsAdmin(L"startmission Cleo mission_01a") == Lines {L"The player is not online."});
	CHECK(RunAsAdmin(L"startmission Anna mission_77").front().starts_with(L"'mission_77' is not one of these: mission_01a, mission_01b, mission_02, "));

	// What this mission does is in tests/world/DATA/MISSIONS/M01A/m01a.ini
	CHECK(RunAsAdmin(L"startmission Anna mission_01a") == Lines {L"Started Mission_01a for Anna."});
	Wait(1);
	CHECK(anna.Read() == Lines {L"Mission trigger start", L"Mission message: It begins", L"Mission trigger the_end"});
	CHECK(RunAsAdmin(L"startmission Anna mission_01a") == Lines {L"Mission_01a is running for Anna. End it with endmission first."});
	Wait(6);
	CHECK(RunAsAdmin(L"endmission") == Lines {L"No mission is running."});
}

TEST_CASE("Dynamic Missions: a mission can be ended before it is over")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	{
		const LoadedPlugin plugin("dynamic_missions");
		CHECK(RunAsAdmin(L"startmission Anna mission_01a") == Lines {L"Started Mission_01a for Anna."});
		Wait(1);
		CHECK(anna.Read().empty());
		CHECK(RunAsAdmin(L"endmission") == Lines {L"Ended Mission_01a for Anna."});

		RunAsAdmin(L"startmission Anna mission_01a");
		anna.Leave();
		CHECK(RunAsAdmin(L"endmission") == Lines {L"No mission is running."});

		CHECK(RunAsAdmin(L"startmission Bob mission_01a") == Lines {L"Started Mission_01a for Bob."});
	}
	Wait(10); // unloading the plugin has ended the mission, so the game does not call it
	CHECK(GetShip(bob) != 0);
}
