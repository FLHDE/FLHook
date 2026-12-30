#include "Test.hpp"

TEST_CASE("Tax: the player who demands it gets the credits")
{
	const LoadedPlugin plugin("tax", R"({"maximumTax": 300, "minimumPlayTime": 0})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();

	CHECK(anna.Say(L"/tax 300") == Lines {L"You have not targeted a player."});
	anna.Target(bob);
	CHECK(anna.Say(L"/tax 301") == Lines {L"The tax can be up to 300 credits."});
	CHECK(anna.Say(L"/tax 300") == Lines {L"You demand a tax of 300 credits from Bob."});
	CHECK(bob.Read() == Lines {L"You have received a tax request: Pay 300 credits to Anna! Type \"/pay\" to pay the tax."});
	CHECK(anna.Say(L"/pay") == Lines {L"Nobody demands a tax from you."});

	CHECK(bob.Say(L"/pay") == Lines {L"You paid the tax."});
	CHECK(anna.Read() == Lines {L"Bob paid the tax!"});
	CHECK(GetCash(anna) == 1300);
	CHECK(GetCash(bob) == 700);
	CHECK(bob.Say(L"/pay") == Lines {L"Nobody demands a tax from you."});
}

TEST_CASE("Tax: nobody loses credits if the other player can't have more")
{
	const LoadedPlugin plugin("tax", R"({"minimumPlayTime": 0})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	anna.Target(bob);
	anna.Say(L"/tax 300");
	RunAsAdmin(L"setcash Anna 999999999");
	(void)bob.Read();

	CHECK(bob.Say(L"/pay") == Lines {L"That is more than a character can have. You still have your credits."});
	CHECK(GetCash(anna) == 999999999);
	CHECK(GetCash(bob) == 1000);
}

TEST_CASE("Tax: a player who leaves without paying is killed")
{
	const LoadedPlugin plugin("tax", R"({"minimumPlayTime": 0})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	anna.Target(bob);
	anna.Say(L"/tax 300");
	bob.Leave();
	const auto messages = anna.Read();
	CHECK(std::ranges::find(messages, L"Bob left without paying the tax.") != messages.end());
}
