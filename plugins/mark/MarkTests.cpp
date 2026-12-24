#include "Test.hpp"

TEST_CASE("Mark: players can mark something")
{
	const LoadedPlugin plugin("mark");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/mark") == Lines {L"You have to be in space."});
	anna.Launch();
	CHECK(anna.Say(L"/mark") == Lines {L"You have not targeted anything."});
	anna.Target(CreateID("li01_01"));
	CHECK(anna.Say(L"/mark") == Lines {L"Marked."});
	CHECK(anna.Say(L"/mark") == Lines {L"It is already marked."});
	CHECK(anna.Say(L"/unmark") == Lines {L"No longer marked."});
	CHECK(anna.Say(L"/unmark") == Lines {L"It is not marked."});

	anna.Say(L"/mark");
	CHECK(anna.Say(L"/unmark all") == Lines {L"Nothing is marked now."});
	CHECK(anna.Say(L"/unmark") == Lines {L"It is not marked."});
}

TEST_CASE("Mark: players can mark something for their group")
{
	const LoadedPlugin plugin("mark");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	for (const auto* player : {&anna, &bob, &cleo})
	{
		player->Launch();
		player->Target(CreateID("li01_01"));
	}
	bob.JoinGroup(anna);
	CHECK(anna.Say(L"/mark group") == Lines {L"Marked for your group."});
	CHECK(bob.Say(L"/mark") == Lines {L"It is already marked."});
	CHECK(cleo.Say(L"/unmark") == Lines {L"It is not marked."});

	CHECK(bob.Say(L"/unmark group") == Lines {L"No longer marked for your group."});
	CHECK(anna.Say(L"/unmark") == Lines {L"It is not marked."});

	CHECK(bob.Say(L"/set groupmarks off") == Lines {L"You no longer get the marks of your group."});
	anna.Say(L"/mark group");
	CHECK(bob.Say(L"/unmark") == Lines {L"It is not marked."});
}

TEST_CASE("Mark: the plugin can't be unloaded, and admins are told about it")
{
	const LoadedPlugin plugin("mark");
	const Lines error {L"This plugin can't be unloaded while the server is running."};
	CHECK(RunAsAdmin(L"unloadplugin mark") == error);
	CHECK(RunAsAdmin(L"reloadplugin mark") == error); // it has no settings
}
