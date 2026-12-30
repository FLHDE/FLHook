#include "Test.hpp"
#include "Watcher.hpp"
#include "Features/Heartbeat.hpp"

#include <iostream>

// These use a small program instead of FLServer.exe, see FakeServer.cpp.

using namespace std::chrono_literals;
using Watcher::End;

/** @brief A server that only does what the test wants, and what FLWatcher has written about it. */
struct WatchedServer
{
	const std::filesystem::path folder = std::filesystem::absolute("../watcher");
	std::filesystem::path file = folder / "FLServer.exe";
	std::string log;

	WatchedServer()
	{
		std::filesystem::remove(folder / "starts.txt");
		std::filesystem::remove_all(folder / "logs");
	}

	/**
	 * @brief Lets FLWatcher start the server.
	 * @param task What the server does.
	 * @param limits How long it may be silent.
	 * @return How the server has ended.
	 */
	End Watch(const std::wstring& task, const Watcher::Limits& limits = {10'000, 1'500})
	{
		const std::ostringstream output;
		auto* console = std::cout.rdbuf(output.rdbuf());
		const auto end = Watcher::Watch(file, L"-c \"" + task + L"\"", limits);
		std::cout.rdbuf(console);
		log = output.str();
		return end;
	}

	/**
	 * @brief Finds how often the server was started.
	 * @return The command lines.
	 */
	std::vector<std::string> GetStarts() const
	{
		std::vector<std::string> starts;
		std::ifstream stream(folder / "starts.txt");
		for (std::string line; std::getline(stream, line);)
			starts.push_back(line);
		return starts;
	}

	/**
	 * @brief Counts the files that show where a server hangs.
	 * @return The number of those that are not empty.
	 */
	int CountDumps() const
	{
		int count = 0;
		std::error_code error;
		for (const auto& dump : std::filesystem::directory_iterator(folder / "logs" / "debug", error))
		{
			if (dump.path().extension() == ".dmp" && dump.file_size() > 0)
				count++;
		}
		return count;
	}
};

TEST_CASE("FLHook shows FLWatcher that it runs")
{
	const HANDLE heartbeat = CreateEventA(nullptr, FALSE, FALSE, Heartbeat::GetName(GetCurrentProcessId()).c_str());
	Wait(12);
	CHECK(WaitForSingleObject(heartbeat, 0) == WAIT_OBJECT_0);
	CHECK(WaitForSingleObject(heartbeat, 0) == WAIT_TIMEOUT); // until the next one
	Wait(12);
	CHECK(WaitForSingleObject(heartbeat, 0) == WAIT_OBJECT_0);
	CloseHandle(heartbeat);
}

TEST_CASE("FLHook warns the admin if FLWatcher does not run")
{
	Wait(12);
	(void)TakeConsole();
	CHECK(Heartbeat::IsWatched());

	WatchServer(false);
	Wait(30);
	auto console = TakeConsole();
	REQUIRE(console.size() == 1); // only once
	CHECK(
	    console[0].ends_with("WARN: FLWatcher is not running, so nothing starts the server again if it crashes or hangs. There are no daily restarts either."));
	CHECK_FALSE(Heartbeat::IsWatched());

	WatchServer(true);
	Wait(30);
	console = TakeConsole();
	REQUIRE(console.size() == 1);
	CHECK(console[0].ends_with("FLWatcher is running now."));
	CHECK(Heartbeat::IsWatched());
}

TEST_CASE("FLWatcher sees that a server was closed or has crashed")
{
	WatchedServer server;
	CHECK(server.Watch(L"close") == End::Closed);
	CHECK(server.log.find("The server is ready.") != std::string::npos);
	CHECK(server.log.find("The server was closed.") != std::string::npos);

	CHECK(server.Watch(L"crash") == End::Closed);
	CHECK(server.log.find("The server has ended with the error 0xC0000005.") != std::string::npos);

	const auto starts = server.GetStarts();
	REQUIRE(starts.size() == 2);
	CHECK(starts[1].ends_with("FLServer.exe\" -c \"crash\""));
	CHECK(server.CountDumps() == 0);
}

TEST_CASE("FLWatcher ends a server that hangs")
{
	WatchedServer server;
	CHECK(server.Watch(L"hang") == End::Hung);
	CHECK(server.log.find("The server hangs.") != std::string::npos);
	CHECK(server.CountDumps() == 1);

	// If it still ran, it would be taken over
	CHECK(server.Watch(L"close") == End::Closed);
	CHECK(server.GetStarts().size() == 2);
}

TEST_CASE("FLWatcher ends a server that does not get ready")
{
	WatchedServer server;
	CHECK(server.Watch(L"never ready", {1'500, 60'000}) == End::NotReady);
	CHECK(server.log.find("The server was not ready after 1 seconds.") != std::string::npos);
	CHECK(server.CountDumps() == 1);
}

TEST_CASE("FLWatcher takes over a server that already runs")
{
	WatchedServer server;
	STARTUPINFOW startup {.cb = sizeof(startup)};
	PROCESS_INFORMATION process {};
	std::wstring command = L"FLServer.exe close";
	REQUIRE(CreateProcessW(server.file.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, server.folder.c_str(), &startup, &process));
	CloseHandle(process.hThread);
	CloseHandle(process.hProcess);

	CHECK(server.Watch(L"hang") == End::Closed);
	CHECK(server.log.find("The server runs already") != std::string::npos);
	CHECK(server.GetStarts().size() == 1);
}

TEST_CASE("FLWatcher tells if there is no server")
{
	WatchedServer server;
	server.file = server.folder / "Nothing.exe";
	CHECK(server.Watch(L"close") == End::NotStarted);
	CHECK(server.log.find("The server can't be started (error 2).") != std::string::npos);
}

TEST_CASE("FLWatcher waits longer if the server keeps crashing")
{
	CHECK(Watcher::GetPause(0s, 5h) == 10s);
	CHECK(Watcher::GetPause(0s, 1s) == 10s);
	CHECK(Watcher::GetPause(10s, 1s) == 20s);
	CHECK(Watcher::GetPause(160s, 1s) == 5min);
	CHECK(Watcher::GetPause(5min, 1s) == 5min);
	CHECK(Watcher::GetPause(5min, 10min) == 10s);
}

TEST_CASE("FLWatcher adds FLHook to the libraries that the server loads")
{
	const auto folder = std::filesystem::absolute("../watcher/new");
	std::filesystem::create_directories(folder);
	std::filesystem::remove(folder / "FLHook.dll");

	bool isLoaded = false;
	const auto start = [&folder, &isLoaded](const std::string& ini) {
		std::ofstream(folder / "dacomsrv.ini", std::ios::binary) << ini;
		const std::ostringstream output;
		auto* console = std::cout.rdbuf(output.rdbuf());
		isLoaded = Watcher::AddFLHook(folder);
		std::cout.rdbuf(console);
		std::ifstream file(folder / "dacomsrv.ini", std::ios::binary);
		return std::string((std::istreambuf_iterator<char>(file)), {});
	};

	const std::string before = "[DACOM]\r\nDllPath = .\\\r\n\r\n[Libraries]\r\nreadfile.dll\r\nx86math.dll\r\n";
	const std::string after = "\r\n[System]\r\n";
	CHECK(start(before + after) == before + after); // without FLHook.dll, the server could not start with it
	CHECK_FALSE(isLoaded);
	std::ofstream(folder / "FLHook.dll") << "FLHook";
	const auto added = start(before + after);
	CHECK(added == before + "FLHook.dll\r\n" + after);
	CHECK(isLoaded);
	CHECK(start(added) == added);
	CHECK(isLoaded);

	CHECK(start("[LIBRARIES]\nreadfile.dll") == "[LIBRARIES]\nreadfile.dll\nFLHook.dll");
	CHECK(start("[Libraries]\n;flhook.dll\n") == "[Libraries]\n;flhook.dll\n"); // an admin wants it like that
	CHECK_FALSE(isLoaded);
	CHECK(start("[System]\n") == "[System]\n");
	CHECK_FALSE(isLoaded);
	std::filesystem::remove_all(folder);
}

TEST_CASE("There is only one FLWatcher for a server")
{
	const WatchedServer server;
	const auto log = server.folder / "logs" / "FLWatcher.log";
	std::filesystem::create_directories(log.parent_path());
	{
		const std::ofstream other(log, std::ios::app, _SH_DENYWR);
		CHECK_FALSE(Watcher::OpenLog(log));
	}
}
