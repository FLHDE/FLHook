#include "Test.hpp"

TEST_CASE("Story Missions: a mission runs until it is over")
{
	const LoadedPlugin plugin("story_missions", R"({"showTriggers": true})");
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(RunAsAdmin(L"storystop") == Lines {L"No mission is running."});
	CHECK(RunAsAdmin(L"storystart Cleo mission_01a") == Lines {L"Cleo is not online. Usage: storystart <player> <mission>"});
	CHECK(RunAsAdmin(L"storystart Anna mission_77").front().starts_with(L"'mission_77' is not one of these: mission_01a, mission_01b, mission_02, "));

	// What this mission does is in tests/world/DATA/MISSIONS/M01A/m01a.ini
	CHECK(RunAsAdmin(L"storystart Anna mission_01a") == Lines {L"Started Mission_01a for Anna."});
	Wait(1);
	CHECK(anna.Read() == Lines {L"Mission trigger start", L"Mission message: It begins", L"Mission trigger the_end"});
	CHECK(RunAsAdmin(L"storystart Anna mission_01a") == Lines {L"Mission_01a is running for Anna. End it with storystop first."});
	Wait(6);
	CHECK(RunAsAdmin(L"storystop") == Lines {L"No mission is running."});
}

TEST_CASE("Story Missions: a mission can be ended before it is over")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	{
		const LoadedPlugin plugin("story_missions");
		CHECK(RunAsAdmin(L"storystart Anna mission_01a") == Lines {L"Started Mission_01a for Anna."});
		Wait(1);
		CHECK(anna.Read().empty());
		CHECK(RunAsAdmin(L"storystop") == Lines {L"Ended Mission_01a for Anna."});

		RunAsAdmin(L"storystart Anna mission_01a");
		anna.Leave();
		CHECK(RunAsAdmin(L"storystop") == Lines {L"No mission is running."});

		CHECK(RunAsAdmin(L"storystart Bob mission_01a") == Lines {L"Started Mission_01a for Bob."});
	}
	Wait(10); // unloading the plugin has ended the mission, so the game does not call it
	CHECK(GetShip(bob) != 0);
}

TEST_CASE("Story Missions: a mission ends with its player, also after they were moved to another system")
{
	const LoadedPlugin plugin("story_missions");
	for (const bool isLeaving : {true, false})
	{
		{
			const Player anna(L"Anna");
			anna.Launch();
			(void)RunAsAdmin(L"storystart Anna mission_01a");
			(void)RunAsAdmin(L"beam Anna li03_01_base");
			if (isLeaving)
				anna.Leave();
			else
				anna.GoToCharacterList();
			CHECK(RunAsAdmin(L"storystop") == Lines {L"No mission is running."});
		}
		Wait(1);
		const Player bob(L"Bob"); // has the client ID that Anna had
	}
}
