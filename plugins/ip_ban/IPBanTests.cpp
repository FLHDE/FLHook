#include "Test.hpp"

constexpr uint LONG_ENOUGH = 10; // to be kicked

TEST_CASE("IP Ban: a banned player is kicked each time that they join")
{
	const LoadedPlugin plugin("ip_ban", R"({"bannedIps": ["127.0.*"]})");
	Player anna(L"Anna");
	for (int i = 0; i < 2; i++)
	{
		INFO("time ", i + 1);
		CHECK(Hk::Client::IsValidClientID(anna.client));
		Wait(LONG_ENOUGH);
		CHECK_FALSE(Hk::Client::IsValidClientID(anna.client));

		anna.ComeBack();
		anna.Select(L"Anna");
	}
}

TEST_CASE("IP Ban: authchar lets an account join that would be banned")
{
	const LoadedPlugin plugin("ip_ban", R"({"bannedIps": ["127.0.*"]})");
	const Player anna(L"Anna");
	CHECK(RunAsAdmin(L"authchar Anna") == Lines {L"The account of Anna can always connect now."});
	Wait(LONG_ENOUGH);
	CHECK_FALSE(Hk::Client::IsValidClientID(anna.client)); // it was too late for the first time
}

TEST_CASE("IP Ban: only some players can be online from the same address")
{
	const LoadedPlugin plugin("ip_ban", R"({"bannedIps": [], "connectionsPerIp": 2})");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	Player berta(L"Berta");
	Wait(LONG_ENOUGH);
	CHECK(IsOnline(anna));
	CHECK(IsOnline(bob));
	CHECK_FALSE(IsOnline(berta));

	bob.Leave();
	berta.ComeBack();
	berta.Select(L"Berta");
	Wait(LONG_ENOUGH);
	CHECK(IsOnline(berta));

	bob.ComeBack(); // this time, Bob is the one who comes last
	bob.Select(L"Bob");
	RunAsAdmin(L"setadmin Bob superadmin");
	Wait(LONG_ENOUGH);
	CHECK_FALSE(IsOnline(bob)); // it was too late for the first time
	bob.ComeBack();
	bob.Select(L"Bob");
	Wait(LONG_ENOUGH);
	CHECK(IsOnline(bob));
}
