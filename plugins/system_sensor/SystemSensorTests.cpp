#include "Test.hpp"

TEST_CASE("System Sensor: players with a sensor see who uses a trade lane, and what they have on board")
{
	const LoadedPlugin plugin("system_sensor", R"({"sensors": [{"system": "li01", "equipment": "power", "network": 1}]})");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	CHECK(anna.Say(L"/net all") == Lines {L"Your ship has no sensor for this system."});
	anna.Launch();
	CHECK(anna.Read() == Lines {L"Your ship can use the sensors in this system. Type /net all to see who uses trade lanes and jump gates."});
	CHECK(anna.Say(L"/net all") == Lines {L"You see all traffic in the network of sensors now."});
	CHECK(anna.Say(L"/showscan Bob") == Lines {L"There is no scan of Bob."});

	RunAsAdmin(L"addcargo Bob commodity_gold 3");
	bob.Launch();
	(void)anna.Read();
	const XGoTradelane tradelane {};
	CallPluginsBefore(HookedCall::IServerImpl__GoTradelane, bob.client, tradelane);
	const auto messages = anna.Read();
	REQUIRE(messages.size() == 1);
	CHECK(messages[0].starts_with(std::format(L"Bob ({}) has entered a trade lane in New York, sector ", bob.client)));
	CHECK(anna.Say(L"/showscan Bob") == Lines {L"Power Plant, Gold"});
}
