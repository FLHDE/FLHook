#include "Test.hpp"

#include "Hooks/Engine/Engine.hpp"

TEST_CASE("Betting: both players pay for a duel, and the winner gets it all")
{
	const LoadedPlugin plugin("betting");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();

	CHECK(anna.Say(L"/duel 600") == Lines {L"You have not targeted a player."});
	anna.Target(bob);
	CHECK(anna.Say(L"/duel 600") == Lines {L"Anna has challenged Bob to a duel for 600 credits."});
	CHECK(GetCash(anna) == 1000);
	CHECK(bob.Say(L"/duel accept") == Lines {L"Bob has accepted the duel with Anna for 600 credits."});
	CHECK(GetCash(anna) == 400);
	CHECK(GetCash(bob) == 400);
	(void)anna.Read();

	RunAsAdmin(L"kill Bob");
	CHECK(anna.Read().front() == L"Anna has won a duel against Bob and receives 1,200 credits.");
	CHECK(GetCash(anna) == 1600);
	CHECK(GetCash(bob) == 400);
}

TEST_CASE("Betting: a duel does not begin without the credits, and nobody pays")
{
	const LoadedPlugin plugin("betting");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	anna.Target(bob);
	anna.Say(L"/duel 600");
	RunAsAdmin(L"setcash Anna 599");
	(void)anna.Read();

	CHECK(bob.Say(L"/duel accept") == Lines {L"The duel is cancelled, because the other player no longer has enough credits."});
	CHECK(anna.Read() == Lines {L"The duel is cancelled, because you no longer have enough credits."});
	CHECK(GetCash(anna) == 599);
	CHECK(GetCash(bob) == 1000);
	CHECK(bob.Say(L"/duel cancel") == Lines {L"You are not in a duel."});

	anna.Say(L"/duel 500");
	CHECK(bob.Say(L"/duel cancel") == Lines {L"Duel cancelled."});
	CHECK(GetCash(anna) == 599);
}

TEST_CASE("Betting: the last player who is alive wins the free-for-all")
{
	const LoadedPlugin plugin("betting");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	for (const auto* player : {&anna, &bob, &cleo})
		player->Launch();

	anna.Say(L"/ffa 300");
	bob.Say(L"/ffa accept");
	cleo.Say(L"/ffa accept");
	CHECK(anna.Read().back() == L"Cleo has joined the FFA. Pot is now at 900 credits.");
	RunAsAdmin(L"kill Anna");
	cleo.Say(L"/ffa cancel");
	CHECK(GetCash(anna) == 700);
	CHECK(GetCash(bob) == 1600);
	CHECK(GetCash(cleo) == 700);
}

TEST_CASE("Betting: whoever starts a free-for-all that nobody joins gets the credits back")
{
	const LoadedPlugin plugin("betting");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();

	anna.Say(L"/ffa 300");
	CHECK(GetCash(anna) == 700);
	(void)bob.Read();
	CHECK(anna.Say(L"/ffa cancel") == Lines {L"The FFA is cancelled, because nobody has joined.", L"You have your 300 credits back."});
	CHECK(bob.Read() == Lines {L"The FFA is cancelled, because nobody has joined."});
	CHECK(GetCash(anna) == 1000);
	CHECK(bob.Say(L"/ffa accept") == Lines {L"There isn't an FFA in this system. Use /ffa to create one."});
}

TEST_CASE("Betting: whoever leaves gives up the free-for-alls in all systems")
{
	const LoadedPlugin plugin("betting");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	for (const auto* player : {&anna, &bob, &cleo})
		player->Launch();
	RunAsAdmin(L"beam Bob li03_01_base");
	bob.Land("li03_01_base");
	bob.Launch();

	anna.Say(L"/ffa 100");
	RunAsAdmin(L"beam Anna li03_01_base");
	anna.Land("li03_01_base");
	anna.Launch();
	bob.Say(L"/ffa 300");
	anna.Say(L"/ffa accept");
	CHECK(GetCash(anna) == 600);

	anna.GoToCharacterList();
	CHECK(GetCash(bob) == 1300);
	CHECK(cleo.Say(L"/ffa accept") == Lines {L"There isn't an FFA in this system. Use /ffa to create one."});
}

TEST_CASE("Betting: a player only gives up a duel when a base lets them dock")
{
	const LoadedPlugin plugin("betting");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	anna.Target(bob);
	anna.Say(L"/duel 600");
	bob.Say(L"/duel accept");
	const uint base = CreateID("li01_02");

	IEngineHook::DockCall(GetShip(anna), base, -1, DOCK_DENIED);
	IEngineHook::DockCall(GetShip(anna), base, -1, DOCK_IN_USE);
	CHECK(GetCash(bob) == 400);

	IEngineHook::DockCall(GetShip(anna), base, 0, PROCEED_DOCK);
	CHECK(GetCash(bob) == 1600);
	CHECK(GetCash(anna) == 400);
}
