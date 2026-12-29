#include "Features/ListServers.hpp"
#include "Test.hpp"

#include <FLHook/Hooks/PatchList.hpp>

/** @brief Stands in for FLServer and for gundll.dll, which would connect to real list servers. */
namespace FakeListServers
{
	static std::vector<std::string> connections; // the addresses, in the order in which they were connected
	static std::vector<CGunWrapper*> entries;    // the connections that got the name of the server
	static uint closed = 0;
	static int status = 0;                     // of all connections
	static std::array<char, 0x1000> server {}; // what FLServer knows about itself
	static CGunWrapper* const OWN = reinterpret_cast<CGunWrapper*>(0x1234);

	/**
	 * @brief Finds the place where FLServer has its own connection.
	 * @return The place.
	 */
	static CGunWrapper*& GetOwnConnection()
	{
		return *reinterpret_cast<CGunWrapper**>(&server[0xC8]);
	}

	/** @brief Stands in for the constructor of CGunWrapper. */
	static CGunWrapper* __fastcall Connect(
	    CGunWrapper* wrapper, void* /*edx*/, const char* /*dll*/, const GUID* /*game*/, const char* host, ulong port, const wchar_t* version)
	{
		connections.push_back(std::format("{}:{} {}", host, port, ToNarrow(version)));
		return wrapper;
	}

	/** @brief Stands in for the function of FLServer that sends the name and the description of the server. */
	static bool __fastcall SendEntry(char* /*server*/)
	{
		entries.push_back(GetOwnConnection());
		return true;
	}

	/**
	 * @brief Replaces the functions of the game.
	 * @param fakes Where the changes are remembered.
	 */
	static void Install(PatchList& fakes)
	{
		const HMODULE dalib = GetModuleHandleA("dalib.dll");
		fakes.Jump(GetProcAddress(dalib, "??0CGunWrapper@@QAE@PBDAAU_GUID@@0KPAG@Z"), Connect);
		fakes.Jump(GetProcAddress(dalib, "??1CGunWrapper@@UAE@XZ"), static_cast<void(__fastcall*)(CGunWrapper*)>([](CGunWrapper*) { closed++; }));
		fakes.Jump(GetProcAddress(dalib, "?Update@CGunWrapper@@QAEXXZ"), static_cast<void(__fastcall*)(CGunWrapper*)>([](CGunWrapper*) {}));
		fakes.Jump(GetProcAddress(dalib, "?GetStatus@CGunWrapper@@QAE?AW4ConnectStatus@IGunConnection@@XZ"),
		    static_cast<int(__fastcall*)(CGunWrapper*)>([](CGunWrapper*) { return status; }));
		fakes.Jump(GetProcAddress(dalib, "?GetConnection@CGunWrapper@@QAEPAUIGunConnection@@XZ"),
		    static_cast<void*(__fastcall*)(CGunWrapper*)>([](CGunWrapper*) -> void* { return nullptr; }));
		fakes.Jump(FLSERVER_ADDR(0xC6F0), SendEntry);

		*reinterpret_cast<const char**>(&server[0x808]) = "own.example.org";
		*reinterpret_cast<uint*>(&server[0x814]) = 2300;
		GetOwnConnection() = OWN;
		fakes.WriteValue(FLSERVER_ADDR(0x278B8), server.data());
		fakes.WriteValue(FLSERVER_ADDR(0x278C0), 1254);
		fakes.WriteValue(FLSERVER_ADDR(0x27868), HANDLE(nullptr));

		connections.clear();
		entries.clear();
		closed = 0;
	}

	/**
	 * @brief Does what FLServer does every second for its own list server.
	 * @param newStatus What gundll.dll says about the connections.
	 */
	static void Update(int newStatus)
	{
		status = newStatus;
		(*reinterpret_cast<void(__fastcall**)(CGunWrapper*)>(FLSERVER_ADDR(0x1B0D0)))(OWN);
	}

	/**
	 * @brief Finds out whether the console has said something, and forgets what it has said.
	 * @param text The text.
	 * @return How many lines had it.
	 */
	static auto CountInConsole(const std::string& text)
	{
		return std::ranges::count_if(TakeConsole(), [&](const std::string& line) { return line.find(text) != std::string::npos; });
	}
} // namespace FakeListServers

using namespace FakeListServers;

TEST_CASE("The server registers with the list servers from the settings")
{
	constexpr int CONNECTING = 1, CONNECTED = 2, DISCONNECTED = 3, FAILED = 4;
	auto& setting = FLHookConfig::Get()->general.moreListServers;

	PatchList fakes;
	Install(fakes);
	setting = {"one.example.org", "OWN.example.org", "two.example.org"}; // FLServer already knows the second one
	ListServers::Start();
	TakeConsole();

	Update(CONNECTING);
	Update(CONNECTING);
	CHECK(connections == std::vector<std::string> {"one.example.org:2300 1254", "two.example.org:2300 1254"});
	CHECK(entries.empty());

	SUBCASE("The name of the server is sent once")
	{
		Update(CONNECTED);
		Update(CONNECTED);
		REQUIRE(entries.size() == 2);
		CHECK(entries[0] != entries[1]);
		CHECK(std::ranges::find(entries, OWN) == entries.end());
		CHECK(GetOwnConnection() == OWN);
		CHECK(CountInConsole("The server is in the list of") == 2);
	}

	SUBCASE("After an interruption, it connects again")
	{
		Update(CONNECTED);
		Update(DISCONNECTED);
		CHECK(closed == 2);
		Update(CONNECTED);
		CHECK(connections.size() == 4);
		CHECK(entries.size() == 4);
		CHECK(CountInConsole("The server is in the list of") == 2); // the admin doesn't need to know
	}

	SUBCASE("The console says only once that a list server doesn't answer")
	{
		for (int i = 0; i < 3; i++)
		{
			Update(FAILED);
			Update(CONNECTING);
		}
		CHECK(CountInConsole("doesn't answer") == 2);
		CHECK(connections.size() == 2); // gundll.dll tries it again with the same connection
	}

	const uint closedBefore = closed;
	ListServers::Stop();
	CHECK(closed == closedBefore + 2);
	setting.clear();
}

TEST_CASE("Without more list servers, FLHook changes nothing")
{
	const auto before = *reinterpret_cast<DWORD*>(FLSERVER_ADDR(0x1B0D0));
	ListServers::Start();
	CHECK(*reinterpret_cast<DWORD*>(FLSERVER_ADDR(0x1B0D0)) == before);
	ListServers::Stop();
}
