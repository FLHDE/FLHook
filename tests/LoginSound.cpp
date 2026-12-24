#include "Test.hpp"

TEST_CASE("Login Sound: players hear a sound when they log in")
{
	const LoadedPlugin plugin("login_sound", R"({"sounds": ["dx_s003x_0801_trent"]})");
	const Player anna(L"Anna");
	(void)FakeNetwork::TakePackets(anna.client);

	SLoginInfo login {};
	wcscpy_s(login.wszAccount, anna.account.c_str());
	CallPluginsAfter(HookedCall::IServerImpl__Login, login, anna.client);
	const auto packets = FakeNetwork::TakePackets(anna.client);
	const uint sound = CreateID("dx_s003x_0801_trent");
	REQUIRE(packets.size() == 1);
	CHECK_FALSE(std::ranges::search(packets[0], std::as_bytes(std::span(&sound, 1))).empty());
}
