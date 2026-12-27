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
