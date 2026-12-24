#include "Test.hpp"
#include "Features/ShutdownTimer.hpp"

/** @brief The limits for memory and load. At the end of the test, they are what they were before. */
struct ChangedLimits
{
	FLHookConfig::Restarts& settings = FLHookConfig::i()->restarts;
	const FLHookConfig::Restarts before = settings;
	uint* load = nullptr; // where FLHook finds the load of the server

	ChangedLimits()
	{
		char* statistics = nullptr;
		memcpy(&statistics, g_FLServerDataPtr + 0x40, sizeof(statistics));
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
	CHECK(anna.Read() == Lines {L"CONSOLE: The server restarts in 1 minute."});
	const auto console = TakeConsole();
	REQUIRE(console.size() == 2); // the reason, and what the players can read
	CHECK(console[0].find("The server restarts because it uses ") != std::string::npos);
	CHECK(console[0].ends_with(" MB of memory, and the limit is 1 MB."));

	RunAsAdmin(L"cancelshutdown");
	CHECK(anna.Read() == Lines {L"CONSOLE: The server does not restart after all."});
	Wait(50);
	CHECK(anna.Read().empty());
}

TEST_CASE("The server restarts if it is too slow for a while")
{
	ChangedLimits limits;
	const Player anna(L"Anna");
	*limits.load = 3001;
	(void)TakeConsole();
	Wait(65);
	CHECK(anna.Read() == Lines {L"CONSOLE: The server restarts in 1 minute."});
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
