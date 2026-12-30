#include "Test.hpp"
#include "Features/ShutdownTimer.hpp"

/** @brief The limits for memory and load. At the end of the test, they are what they were before. */
struct ChangedLimits
{
	FLHookConfig::Restarts& settings = FLHookConfig::Get()->restarts;
	const FLHookConfig::Restarts before = settings;
	uint* load = nullptr; // where FLHook finds the load of the server

	ChangedLimits()
	{
		char* statistics = nullptr;
		memcpy(&statistics, flServerData + 0x40, sizeof(statistics));
		load = reinterpret_cast<uint*>(statistics + 0x204);
	}

	~ChangedLimits()
	{
		settings = before;
		*load = 0;
		ShutdownTimer::Cancel();
	}
	ChangedLimits(const ChangedLimits&) = delete;
	ChangedLimits& operator=(const ChangedLimits&) = delete;
};

TEST_CASE("The server restarts if it uses too much memory, unless an admin cancels it")
{
	ChangedLimits limits;
	const Player anna(L"Anna");
	limits.settings.maximumMemory = 1;
	(void)TakeConsole();
	Wait(55);
	CHECK(anna.Read().empty());
	Wait(10);
	CHECK(anna.Read() == Lines {L"CONSOLE: The server restarts in 1 minute. Please log off NOW!"});
	const auto console = TakeConsole();
	REQUIRE(console.size() == 2); // the reason, and what the players can read
	CHECK(console[0].find("The server restarts because it uses ") != std::string::npos);
	CHECK(console[0].ends_with(" MB of memory, and the limit is 1 MB."));

	RunAsAdmin(L"cancelshutdown");
	CHECK(anna.Read() == Lines {L"CONSOLE: The server does not restart after all."});
	Wait(50);
	CHECK(anna.Read().empty());
}

TEST_CASE("Players get the warnings from the settings before a daily restart")
{
	ChangedLimits limits;
	const Player anna(L"Anna");

	// In 3 to 4 minutes, so the first warning is over already
	const auto restart = static_cast<time_t>(Hk::Time::GetUnixMiliseconds() / 60'000 * 60 + 4ULL * 60);
	tm clock {};
	localtime_s(&clock, &restart);
	FLHookConfig::TimeOfDay time;
	time.hour = clock.tm_hour;
	time.minute = clock.tm_min;
	limits.settings.times = {time};
	using Warning = FLHookConfig::RestartWarning;
	limits.settings.warnings = {Warning(0.5, L"Dock now!"), Warning(60, L"One hour left"), Warning(2, L"Restart in %time. See you soon")};

	const auto wait = [&anna](uint seconds) {
		const auto left = ShutdownTimer::GetSecondsUntilRestart();
		REQUIRE(left);
		REQUIRE(*left > seconds);
		Wait(*left - seconds);
		return anna.Read();
	};
	CHECK(wait(125).empty());
	CHECK(wait(115) == Lines {L"CONSOLE: Restart in 2 minutes. See you soon"});
	CHECK(wait(35).empty());
	CHECK(wait(25) == Lines {L"CONSOLE: Dock now!"});
	CHECK(IsOnline(anna));
	CHECK(wait(5).empty());

	RunAsAdmin(L"cancelshutdown");
	CHECK(anna.Read() == Lines {L"CONSOLE: The server does not restart after all."});
	CHECK(*ShutdownTimer::GetSecondsUntilRestart() > 80'000); // tomorrow
}

TEST_CASE("There are no daily restarts without FLWatcher, because nothing would start the server again")
{
	ChangedLimits limits;
	limits.settings.times = {FLHookConfig::TimeOfDay()};
	const Player anna(L"Anna");
	CHECK(ShutdownTimer::GetSecondsUntilRestart());

	WatchServer(false);
	Wait(11); // until the next heartbeat
	CHECK(!ShutdownTimer::GetSecondsUntilRestart());
	CHECK(anna.Say(L"/nextrestart") == Lines {L"The server has no daily restart."});

	WatchServer(true);
	Wait(11);
	CHECK(ShutdownTimer::GetSecondsUntilRestart());
}

TEST_CASE("The server restarts if it is too slow for a while")
{
	ChangedLimits limits;
	const Player anna(L"Anna");
	*limits.load = 3001;
	(void)TakeConsole();
	Wait(65);
	CHECK(anna.Read() == Lines {L"CONSOLE: The server restarts in 1 minute. Please log off NOW!"});
	const auto console = TakeConsole();
	REQUIRE(console.size() == 2); // the reason, and what the players can read
	CHECK(console[0].ends_with("The server restarts because its load is 3001 ms, and the limit is 3000 ms."));
	CHECK(anna.Say(L"/nextrestart").front().starts_with(L"The server restarts in 5"));

	Wait(50);
	CHECK(IsOnline(anna));
	Wait(10);
	CHECK_FALSE(IsOnline(anna)); // everyone is kicked right before the server closes
}

TEST_CASE("The server does not restart because of a short peak, or without limits")
{
	ChangedLimits limits;
	const Player anna(L"Anna");
	SUBCASE("")
	{
		*limits.load = 5000;
		Wait(50);
		*limits.load = 20;
		Wait(2);
		*limits.load = 5000;
		Wait(50);
	}
	SUBCASE("")
	{
		limits.settings.maximumLoad = 0;
		limits.settings.maximumMemory = 0;
		*limits.load = 5000;
		Wait(100);
	}
	CHECK(anna.Read().empty());
	CHECK(anna.Say(L"/nextrestart") == Lines {L"The server has no daily restart."});
}
