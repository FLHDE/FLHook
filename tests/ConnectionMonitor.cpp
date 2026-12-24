#include "FakeNetwork.hpp"
#include "Test.hpp"

/**
 * @brief Checks whether a player can join the server.
 * @param player The player, who is not on the server.
 * @return True if they can.
 */
static bool CanJoin(Player& player)
{
	player.ComeBack();
	const bool canJoin = IsOnline(player);
	player.Leave();
	return canJoin;
}

TEST_CASE("Connection Monitor: players see how good a connection is")
{
	const LoadedPlugin plugin("connection_monitor", R"({"pingTime": 4, "maximumPing": 400, "lossTime": 8, "lagUpdates": 4})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	CHECK(anna.Say(L"/ping") == Lines {L"Ping: n/a Fluct: n/a Loss: n/a Lag: n/a"});

	auto& connection = FakeNetwork::GetConnection(bob.client);
	connection.dwRoundTripLatencyMS = 150;
	for (int i = 0; i < 20; i++)
	{
		connection.dwPacketsSentGuaranteed += 100;
		connection.dwPacketsDropped += 5;
		Wait(1);
	}
	CHECK(anna.Say(L"/ping") == Lines {L"Ping: 50ms (Max: 400ms) Fluct: 0ms Loss: 0% Lag: n/a"});
	anna.Launch();
	bob.Launch();
	anna.Target(bob);
	CHECK(anna.Say(L"/ping") == Lines {L"Ping (target): 150ms (Max: 400ms) Fluct: 0ms Loss: 5% Lag: n/a"});
	CHECK(RunAsProgram(L"getstats") ==
	    Lines {std::format(L"charname=Anna clientid={} loss=0 lag=0 pingfluct=0 saturation=0 txqueue=0\n", anna.client),
	        std::format(L"charname=Bob clientid={} loss=5 lag=0 pingfluct=0 saturation=0 txqueue=0\n", bob.client),
	        L"OK"});

	// Each update says that a second has passed since the last one, but two of them arrive later than that
	SSPObjUpdateInfo update {};
	update.ship = GetShip(anna);
	update.vPos = Hk::Solar::GetLocation(update.ship, IdType::Ship).value().first;
	update.vDir = {1, 0, 0, 0};
	for (const uint seconds : {1, 1, 1, 3, 3, 1})
	{
		Wait(seconds);
		update.dTimestamp++;
		GetServer().SPObjUpdate(update, anna.client);
	}
	anna.Target(0u);
	CHECK(anna.Say(L"/ping").front().ends_with(L" Lag: 50%"));
}

TEST_CASE("Connection Monitor: players with a bad connection are banned for an hour")
{
	const LoadedPlugin plugin(
	    "connection_monitor", R"({"pingTime": 4, "maximumPing": 400, "maximumFluctuation": 100, "maximumLoss": 10, "lossTime": 4, "lagUpdates": 4})");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	(void)bob.Read();

	uint fluctuation = 0;
	uint lost = 0;
	std::wstring reason;
	auto& connection = FakeNetwork::GetConnection(bob.client);
	SUBCASE("ping")
	{
		connection.dwRoundTripLatencyMS = 500;
		reason = L"High ping";
	}
	SUBCASE("fluctuation")
	{
		fluctuation = 300;
		reason = L"High ping fluctuation";
	}
	SUBCASE("loss")
	{
		lost = 20;
		reason = L"High loss";
	}
	Lines messages;
	for (uint i = 0; i < 20 && IsOnline(bob); i++)
	{
		connection.dwRoundTripLatencyMS += i % 2 ? 0 - fluctuation : fluctuation;
		connection.dwPacketsSentGuaranteed += 100;
		connection.dwPacketsDropped += lost;
		Wait(1);
		std::ranges::copy(bob.Read(), std::back_inserter(messages));
	}
	CHECK(messages == Lines {L"You will be kicked. Reason: " + reason});
	CHECK_FALSE(IsOnline(bob));
	CHECK(IsOnline(anna));

	CHECK_FALSE(CanJoin(bob));
	Wait(3600 + 15); // FLHook looks for bans that are over every 15 seconds
	CHECK(CanJoin(bob));
}

TEST_CASE("Connection Monitor: nobody is kicked while the server has little to do")
{
	const LoadedPlugin plugin("connection_monitor", R"({"pingTime": 4, "maximumPing": 40, "minimumServerLoad": 1})");
	const Player anna(L"Anna");
	Wait(20);
	CHECK(IsOnline(anna));
}

TEST_CASE("Connection Monitor: the time for measuring can't be 0")
{
	(void)TakeConsole();
	const LoadedPlugin plugin("connection_monitor", R"({"pingTime": 0, "lossTime": 0})");
	const auto console = TakeConsole();
	CHECK(std::ranges::count_if(console, [](const auto& line) { return line.find("Time can't be 0 ") != std::string::npos; }) == 2);
	const Player anna(L"Anna");
	Wait(20);
	CHECK(anna.Say(L"/ping") == Lines {L"Ping: n/a Fluct: n/a Loss: n/a Lag: n/a"});
}
