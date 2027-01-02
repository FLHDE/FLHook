#define DOCTEST_CONFIG_IMPLEMENT
#include "Test.hpp"
#include "GameCode.hpp"

#include "Admin/AdminConsole.hpp"
#include "Features/Heartbeat.hpp"
#include "Hooks/Install.hpp"
#include <FLHook/Hooks/PatchList.hpp>

#include <iostream>

static PatchList fakes;
static std::vector<std::string> console;
static std::string consoleOfTest;

/** @brief Finds what FLHook has written to its console since the last time. */
std::vector<std::string> TakeConsole()
{
	return std::exchange(console, {});
}

/**
 * @brief Stands in for the console of FLHook, which is a list here.
 * @param color The color, which the tests ignore.
 * @param text The text.
 */
static void Write([[maybe_unused]] AdminConsole::Color color, const std::string& text)
{
	console.push_back(text);
	consoleOfTest += text + "\n";

	// FLHook goes on after most crashes, but a test must not hide them
	if (doctest::is_running_in_test && text.find("Exception in ") != std::string::npos)
		FAIL_CHECK(text);
}

/** @brief Shows what FLHook has written to its console if a test fails. */
struct ConsoleOfFailedTests final : doctest::IReporter
{
	explicit ConsoleOfFailedTests(const doctest::ContextOptions&) {}

	void test_case_start(const doctest::TestCaseData&) override { consoleOfTest.clear(); }
	void test_case_end(const doctest::CurrentTestCaseStats& result) override
	{
		if (result.failure_flags)
			std::cout << "The console of FLHook:\n" << consoleOfTest << "\n";
	}

	void report_query(const doctest::QueryData&) override {}
	void test_run_start() override {}
	void test_run_end(const doctest::TestRunStats&) override {}
	void test_case_reenter(const doctest::TestCaseData&) override {}
	void test_case_exception(const doctest::TestCaseException&) override {}
	void subcase_start(const doctest::SubcaseSignature&) override {}
	void subcase_end() override {}
	void log_assert(const doctest::AssertData&) override {}
	void log_message(const doctest::MessageData&) override {}
	void test_case_skipped(const doctest::TestCaseData&) override {}
};
DOCTEST_REGISTER_LISTENER("console", 1, ConsoleOfFailedTests);

static mstime waited = 0;

/**
 * @brief Stands in for the time of FLHook.
 * @return The time in milliseconds, with what the tests have waited.
 */
static mstime GetTime()
{
	using namespace std::chrono;
	return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count() + waited;
}

/** @brief Lets the server run as if some time had passed. */
void Wait(uint seconds)
{
	// FLServer.exe tells the server how much time has passed. Without that, nothing moves, and what was destroyed remains.
	constexpr int STEPS = 4; // for each second
	constexpr float STEP = 1.0f / STEPS;
	for (uint i = 0; i < seconds; i++)
	{
		waited += 1000;
		for (int step = 0; step < STEPS; step++)
		{
			Timing::UpdateGlobalTime(STEP);
			GetServer().ElapseTime(STEP);
			IServerImplHook::Update();
		}
	}
}

/** @brief Puts the clock of FLHook forward. */
void SkipTime(uint seconds)
{
	waited += seconds * 1000ULL;
}

/** @brief Creates what FLHook reads from FLServer.exe: the load of the server, the number of players and the window, which does not exist here. */
static void FakeFLServer()
{
	static std::array<char, 0x210> statistics {};
	static std::array<char*, 17> server {};
	server[0x40 / sizeof(char*)] = statistics.data();
	fakes.WriteValue(FLSERVER_ADDR(0x277EC), server.data());

	static std::array<char*, 17> window {};
	fakes.WriteValue(FLSERVER_ADDR(0x26C78), window.data());
}

/** @brief Stands in for FLWatcher. */
void WatchServer(bool isWatched)
{
	static HANDLE heartbeat = nullptr;
	if (heartbeat)
		CloseHandle(heartbeat);
	heartbeat = isWatched ? CreateEventA(nullptr, FALSE, FALSE, Heartbeat::GetName(GetCurrentProcessId()).c_str()) : nullptr;
}

/**
 * @brief Writes the settings of FLHook. The plugins have their default settings. The tests don't use a real list server, and don't restart at night. One of
 * the settings doesn't exist, for the tests of the log.
 * @param loadAllPlugins Whether FLHook loads all plugins when it starts, or none.
 */
static void WriteSettings(bool loadAllPlugins)
{
	std::filesystem::remove_all("config");
	std::ofstream("FLHook.json") << std::format(
	    R"({{"general": {{"moreListServers": [], "nonsense": 1}}, "plugins": {{"loadAllPlugins": {}, "plugins": []}}, "restarts": {{"times": []}}}})",
	    loadAllPlugins);
}

/**
 * @brief Ends the tests if something at the start has not worked.
 * @param isOk Whether it has worked.
 * @param what What it is.
 */
static void Check(bool isOk, const char* what)
{
	if (isOk)
		return;
	std::cerr << what << " failed\n";
	std::exit(1);
}

/** @brief Writes settings for the plugins that create something when the server starts. What their default settings need is not in the world of the tests. */
static void WriteSettingsForStart()
{
	std::filesystem::create_directory("config");
	std::ofstream("config/npc_control.json")
	    << R"({"npcs": {"guard": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "li_n_grp", "pilot": "pilot_pirate_ace"}}, "fleets": {},
		"startupNpcs": [{"npc": "guard", "system": "li01", "position": {"x": 0, "y": 5000, "z": 0}, "chance": 100}]})";
	std::ofstream("config/solar_control.json")
	    << R"({"solars": {"station": {"archetype": "largestation1", "faction": "li_n_grp", "nameId": 1}}, "formations": {"stations": [{"solar": "station"}]},
		"startupSolars": [{"solar": "station", "system": "li01", "position": {"x": 0, "y": 9000, "z": 0}, "chance": 100}]})";
	std::ofstream("config/startup_solars.json")
	    << R"({"families": [{"name": "Stations", "formations": [{"formation": "stations", "npcs": {"guard": 1}}], "locations": [{"system": "li03"}],
		"chance": 100, "count": 1}]})";
}

/** @brief Checks that all plugins have started without an error, and unloads them. Each test loads those that it needs. */
static void EndStartOfPlugins()
{
	bool hasErrors = false;
	for (const auto& line : TakeConsole())
	{
		if (line.find("ERR") == std::string::npos)
			continue;
		std::cerr << line << '\n';
		hasErrors = true;
	}
	Check(!hasErrors, "Starting the server with all plugins");

	PluginManager::Get()->UnloadAll();
	WriteSettings(false);
	FLHookConfig::Get()->plugins.loadAllPlugins = false;
}

/** @brief Does what FLServer.exe does when it starts. FLHook starts like it always does, because the server calls it. */
static void StartServer()
{
	std::filesystem::remove_all("save");
	std::filesystem::remove("logs/FLHook.log");
	WriteSettings(true); // some mistakes only happen if the plugins are there before the server starts, as they usually are
	WriteSettingsForStart();
	fakes.Jump(&AdminConsole::Open, +[] {});
	fakes.Jump(&AdminConsole::Write, Write);
	fakes.Jump(&Hk::Time::GetUnixMiliseconds, GetTime);
	fakes.Jump(&Hk::Time::GetUnixSeconds, +[] { return static_cast<uint>(GetTime() / 1000); });
	FakeNetwork::Install();

	flServerExe = LoadLibraryExA("FLServer.exe", nullptr, DONT_RESOLVE_DLL_REFERENCES);
	Check(flServerExe, "Loading FLServer.exe");
	FakeFLServer();
	InstallHooksWhenLoaded();

	(void)CoInitialize(nullptr); // the game uses the XML parser of Windows for the chat

	Check(DALib::Startup(nullptr, "DACOMsrv.ini"), "DALib::Startup");
	DALib::OpenData("..\\DATA");
	SetIsMPServer(true);
	Check(LoadLibraryA("dpnet.dll"), "Loading dpnet.dll");
	WSADATA winsockData;
	Check(WSAStartup(MAKEWORD(2, 2), &winsockData) == 0, "WSAStartup"); // the real dpnet.dll does this as well

	WatchServer(true);

	static SStartupInfo info {};
	strcpy_s(info.szNetworkLibrary, "remoteclient.dll");
	strcpy_s(info.szSettingsFile, "freelancer.ini");
	info.iMaxPlayers = 10;
	info.bAllowNewAccounts = true;
	Check(IServerImplHook::Startup(info), "Starting the server");
	IServerImplHook::Update();
	EndStartOfPlugins();
}

/**
 * @brief Starts the server, runs the tests, and checks that FLHook undoes its changes to the game.
 * @param argc The number of arguments.
 * @param argv The arguments, which are those of doctest.
 * @return 0 if everything is fine.
 */
int main(int argc, char** argv)
{
	std::filesystem::current_path(std::filesystem::path(argv[0]).parent_path());
	StartServer();
	const int result = doctest::Context(argc, argv).run();

	RemoveHooks();
	if (!IsGameCodeUnchanged())
	{
		std::cout << "FLHook has not undone all of its changes to the code of the game\n";
		return 1;
	}
	return result;
}
