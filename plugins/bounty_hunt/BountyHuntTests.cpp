#include "Test.hpp"

TEST_CASE("Bounty Hunt: whoever kills the player gets the credits")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	bob.Launch();
	cleo.Launch();
	Wait(60);

	CHECK(anna.Say(L"/bounty") == Lines {L"There are no bounties at the moment."});
	CHECK(anna.Say(L"/bounty place Bob 2000") == Lines {L"This costs 2,000 credits, but you only have 1,000."});
	CHECK(anna.Say(L"/bounty place Bob 400 10") == Lines {L"CONSOLE: Anna offers 400 credits for killing Bob in 10 minutes."});
	CHECK(anna.Say(L"/bounty place Bob 100") == Lines {L"You already have a bounty on this player."});
	CHECK(GetCash(anna) == 600);
	CHECK(bob.Say(L"/bounty") == Lines {L"You can earn these bounties:", L"Kill Bob and earn 400 credits (10 minutes left)"});

	(void)cleo.Read();
	cleo.Shoot(GetShip(bob), 1000);
	CHECK(cleo.Read() == Lines {L"CONSOLE: Cleo has killed Bob and earned 400 credits.", L"Death: Bob was killed by Cleo (Gun)"});
	CHECK(GetCash(cleo) == 1400);
	CHECK(anna.Say(L"/bounty") == Lines {L"There are no bounties at the moment."});
}

TEST_CASE("Bounty Hunt: a player who survives gets the credits")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	anna.Say(L"/bounty place Bob 400 2");
	(void)bob.Read();

	RunAsAdmin(L"kill Bob");
	CHECK(bob.Read().front() == L"CONSOLE: The hunt for Bob still goes on.");
	bob.GoToCharacterList(); // this is how the game respawns
	bob.Select(L"Bob");
	(void)bob.Read();
	Wait(200); // the plugin only looks once per minute
	CHECK(bob.Read() == Lines {L"CONSOLE: Bob was not hunted down and earned 400 credits."});
	CHECK(GetCash(bob) == 1400);
	CHECK(GetCash(anna) == 600);
}

TEST_CASE("Bounty Hunt: the credits are returned if the player leaves")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	anna.Say(L"/bounty place Bob 400");

	bob.Leave();
	CHECK(anna.Read() == Lines {L"CONSOLE: The coward Bob has fled. Anna has been refunded."});
	CHECK(GetCash(anna) == 1000);
	bob.ComeBack();
}

TEST_CASE("Bounty Hunt: the credits are returned if the player selects a character without having died")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Say(L"/bounty place Bob 400");

	bob.GoToCharacterList();
	bob.Select(L"Bob");
	CHECK(anna.Read() == Lines {L"CONSOLE: The coward Bob has fled. Anna has been refunded."});
	CHECK(GetCash(anna) == 1000);
}

TEST_CASE("Bounty Hunt: a bounty ends even if the character that has paid for it was deleted")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	{
		const Player cleo(L"Cleo");
		cleo.Say(L"/bounty place Bob 400 2");
		anna.Say(L"/bounty place Bob 300 10");
	}
	bob.Leave();
	CHECK(anna.Say(L"/bounty") == Lines {L"There are no bounties at the moment."});
	CHECK(GetCash(anna) == 1000);
}

TEST_CASE("Bounty Hunt: bounties are kept when the settings change")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Say(L"/bounty place Bob 400 10");

	CHECK(plugin.ChangeSettings(R"({"defaultHuntTime": 20})") == Lines {L"Bounty Hunt has read its settings again."});
	CHECK(anna.Say(L"/bounty").back() == L"Kill Bob and earn 400 credits (10 minutes left)");
	CHECK(bob.Say(L"/bounty place Anna 400") == Lines {L"CONSOLE: Bob offers 400 credits for killing Anna in 20 minutes."});
}

TEST_CASE("Bounty Hunt: the killer gets the credits even if nobody is told about the death")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	bob.Launch();
	cleo.Launch();
	Wait(60);
	anna.Say(L"/bounty place Bob 400 10");
	(void)cleo.Read();

	auto& messages = FLHookConfig::Get()->messages;
	const auto before = messages;
	SUBCASE("because the messages are switched off")
	{
		messages.dieMsg = false;
	}
	SUBCASE("because this message is empty")
	{
		messages.deaths.killedByPlayer = L"";
	}
	cleo.Shoot(GetShip(bob), 1000);
	messages = before;

	CHECK(cleo.Read() == Lines {L"CONSOLE: Cleo has killed Bob and earned 400 credits."});
	CHECK(GetCash(cleo) == 1400);
	CHECK(anna.Say(L"/bounty") == Lines {L"There are no bounties at the moment."});
}

TEST_CASE("Bounty Hunt: the time is over at the right moment, not only when the plugin looks")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	const Player cleo(L"Cleo");
	const auto placeOldBounty = [&] {
		anna.Say(L"/bounty place Bob 400 1");
		(void)cleo.Read();
		SkipTime(61);
	};

	SUBCASE("and somebody kills the target too late")
	{
		bob.Launch();
		cleo.Launch();
		Wait(60);
		placeOldBounty();
		cleo.Shoot(GetShip(bob), 1000);
		CHECK(cleo.Read() == Lines {L"CONSOLE: Bob was not hunted down and earned 400 credits.", L"Death: Bob was killed by Cleo (Gun)"});
		bob.GoToCharacterList();
	}
	SUBCASE("and the target leaves")
	{
		placeOldBounty();
		bob.Leave();
		CHECK(cleo.Read() == Lines {L"CONSOLE: Bob was not hunted down and earned 400 credits."});
		bob.ComeBack();
	}
	SUBCASE("and the target goes to the list of characters")
	{
		placeOldBounty();
		bob.GoToCharacterList();
	}
	bob.Select(L"Bob");
	CHECK(GetCash(bob) == 1400);
	CHECK(GetCash(cleo) == 1000);
	CHECK(GetCash(anna) == 600);
	Wait(61);
	CHECK(GetCash(bob) == 1400);
}

TEST_CASE("Bounty Hunt: a killer who can't have more credits gets them later")
{
	const LoadedPlugin plugin("bounty_hunt");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	const Player cleo(L"Cleo");
	bob.Launch();
	cleo.Launch();
	Wait(60);
	anna.Say(L"/bounty place Bob 400 2");
	RunAsAdmin(L"setcash Cleo 999999999");
	(void)cleo.Read();

	cleo.Shoot(GetShip(bob), 1000);
	CHECK(cleo.Read() == Lines {L"Death: Bob was killed by Cleo (Gun)"});
	CHECK(anna.Say(L"/bounty") == Lines {L"There are no bounties at the moment."});

	bob.Leave();
	Wait(200); // the time for the hunt is over as well
	CHECK(anna.Read().empty());
	CHECK(GetCash(anna) == 600);
	CHECK(GetCash(cleo) == 999999999);

	RunAsAdmin(L"setcash Cleo 1000");
	(void)cleo.Read();
	Wait(61);
	CHECK(cleo.Read() == Lines {L"CONSOLE: Cleo has killed Bob and earned 400 credits."});
	Wait(61);
	CHECK(cleo.Read().empty());
	CHECK(GetCash(cleo) == 1400);

	bob.ComeBack();
	bob.Select(L"Bob");
	CHECK(GetCash(bob) == 1000);
}
