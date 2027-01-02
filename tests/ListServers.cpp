#include "Features/ListServers.hpp"
#include "Test.hpp"

#include <FLHook/Hooks/PatchList.hpp>

/** @brief Stands in for FLServer and for the connections of gundll.dll, which would go to real list servers. */
namespace FakeListServers
{
	static std::vector<std::string> connections; // the addresses, in the order in which they were connected
	static std::vector<CGunWrapper*> entries;    // the connections that got the name of the server
	static uint closed = 0;
	static int status = 0;                     // of all connections
	static std::array<char, 0x1000> server {}; // what FLServer knows about itself
	static std::array<const void*, 16> own {}, unknown {};
	static CGunWrapper* const OWN = reinterpret_cast<CGunWrapper*>(own.data());
	static CGunWrapper* const UNKNOWN = reinterpret_cast<CGunWrapper*>(unknown.data()); // neither of FLServer nor of FLHook
	static constexpr HRESULT ACCEPTED = S_OK, REFUSED = E_INVALIDARG;

	/** @brief The real gundll.dll, which reads the answers. */
	struct GunDll final
	{
		HMODULE dll = LoadLibraryA("gundll.dll");
		GunDll() { REQUIRE(dll); }
		~GunDll() { FreeLibrary(dll); }
		GunDll(const GunDll&) = delete;
		GunDll& operator=(const GunDll&) = delete;

		/**
		 * @brief Lets gundll.dll handle an answer as if a list server had sent it.
		 * @param reader The connection that gets it.
		 * @param result What the list server says.
		 * @param type What it answers. This is an entry of a server.
		 */
		void Answer(CGunWrapper* reader, HRESULT result, uint type = 0x7200) const
		{
			static int deleted = 0;
			static const std::array<void*, 2> functions = {
			    nullptr, reinterpret_cast<void*>(static_cast<void(__fastcall*)(void*, void*, int)>([](void*, void*, int) { deleted++; }))};
			std::array<uint, 9> answer {reinterpret_cast<uint>(functions.data()), 0, type};
			answer[8] = result;
			const std::array<uint, 6> message {4, 1, 0, 0, reinterpret_cast<uint>(answer.data())};
			std::array<uint, 32> connection {};
			connection[0x34 / 4] = reinterpret_cast<uint>(reader);

			const int deletedBefore = deleted;
			const auto handle = reinterpret_cast<HRESULT(__stdcall*)(void*, const void*)>(reinterpret_cast<char*>(dll) + 0x73D0);
			CHECK(handle(connection.data(), message.data()) == S_OK);
			CHECK(deleted == deletedBefore + 1); // it does this itself, whether somebody reads the answer or not
		}
	};

	/**
	 * @brief Finds the place where FLServer has its own connection.
	 * @return The place.
	 */
	static CGunWrapper*& GetOwnConnection()
	{
		return *reinterpret_cast<CGunWrapper**>(&server[0xC8]);
	}

	/**
	 * @brief Gives a connection the functions that gundll.dll calls. They are those of the game.
	 * @param wrapper The connection.
	 */
	static void SetFunctions(CGunWrapper* wrapper)
	{
		*reinterpret_cast<const void**>(wrapper) = reinterpret_cast<const void*>(GetProcAddress(GetModuleHandleA("dalib.dll"), "??_7CGunWrapper@@6B@"));
	}

	/** @brief Stands in for the constructor of CGunWrapper. */
	static CGunWrapper* __fastcall Connect(
	    CGunWrapper* wrapper, void* /*edx*/, const char* /*dll*/, const GUID* /*game*/, const char* host, ulong port, const wchar_t* version)
	{
		connections.push_back(std::format("{}:{} {}", host, port, ToNarrow(version)));
		SetFunctions(wrapper);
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
		SetFunctions(OWN);
		SetFunctions(UNKNOWN);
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

	const GunDll gunDll;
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
		CHECK(TakeConsole().empty()); // nobody knows yet whether it is in the lists
	}

	SUBCASE("The console says which list servers accept the server, and which don't")
	{
		Update(CONNECTED);
		gunDll.Answer(entries[0], REFUSED);
		gunDll.Answer(entries[1], ACCEPTED);
		gunDll.Answer(OWN, ACCEPTED);
		const auto lines = TakeConsole();
		REQUIRE(lines.size() == 3);
		CHECK(lines[0].find("The list server one.example.org has refused the server (error 0x80070057)") != std::string::npos);
		CHECK(lines[1].ends_with("The server is in the list of two.example.org now."));
		CHECK(lines[2].ends_with("The server is in the list of own.example.org now."));

		// More answers for the same connection
		gunDll.Answer(entries[0], ACCEPTED);
		gunDll.Answer(entries[0], REFUSED);
		gunDll.Answer(entries[1], ACCEPTED);
		SkipTime(120);
		Update(CONNECTED);
		CHECK(TakeConsole().empty());

		// The admin has stopped the other server
		Update(DISCONNECTED);
		Update(CONNECTED);
		gunDll.Answer(entries[2], ACCEPTED);
		CHECK(CountInConsole("The server is in the list of one.example.org now.") == 1);
	}

	SUBCASE("The list server of FLServer can refuse the server as well")
	{
		Update(CONNECTED);
		gunDll.Answer(OWN, REFUSED);
		CHECK(CountInConsole("The list server own.example.org has refused the server (error 0x80070057)") == 1);
	}

	SUBCASE("Other answers and other connections don't matter")
	{
		Update(CONNECTED);
		gunDll.Answer(entries[0], REFUSED, 0x7202);
		gunDll.Answer(UNKNOWN, REFUSED);
		CHECK(TakeConsole().empty());
	}

	SUBCASE("The console says once that a list server is connected, but gives no answer")
	{
		Update(CONNECTED);
		gunDll.Answer(entries[1], ACCEPTED);
		TakeConsole();
		SkipTime(61);
		Update(CONNECTED);
		Update(CONNECTED);
		const auto lines = TakeConsole();
		REQUIRE(lines.size() == 2);
		CHECK(lines[0].ends_with("The list server own.example.org doesn't say whether the server is in its list."));
		CHECK(lines[1].ends_with("The list server one.example.org doesn't say whether the server is in its list."));
	}

	SUBCASE("After an interruption, it connects again")
	{
		Update(CONNECTED);
		gunDll.Answer(entries[0], ACCEPTED);
		gunDll.Answer(entries[1], ACCEPTED);
		Update(DISCONNECTED);
		CHECK(closed == 2);
		Update(CONNECTED);
		CHECK(connections.size() == 4);
		REQUIRE(entries.size() == 4);
		gunDll.Answer(entries[2], ACCEPTED);
		gunDll.Answer(entries[3], ACCEPTED);
		CHECK(CountInConsole("The server is in the list of") == 2); // the admin doesn't need to know
	}

	SUBCASE("After 13 hours, it connects again, but only once")
	{
		Update(CONNECTED);
		gunDll.Answer(entries[0], REFUSED);
		SkipTime(13 * 60 * 60 + 1);
		Update(CONNECTED);
		CHECK(closed == 2);
		TakeConsole();
		for (int i = 0; i < 3; i++)
			Update(CONNECTED);
		CHECK(connections.size() == 4);
		REQUIRE(entries.size() == 4);
		gunDll.Answer(entries[2], ACCEPTED);
		CHECK(CountInConsole("The server is in the list of one.example.org now.") == 1);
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

TEST_CASE("Without more list servers, FLHook only reads the answers of the one that FLServer knows, and undoes all changes at the end")
{
	const GunDll gunDll;
	PatchList fakes;
	Install(fakes);
	const auto* function = reinterpret_cast<DWORD*>(FLSERVER_ADDR(0x1B0D0));
	const auto* jump = reinterpret_cast<WORD*>(reinterpret_cast<char*>(gunDll.dll) + 0x73EF);
	const auto functionBefore = *function;
	const auto jumpBefore = *jump;
	TakeConsole();

	ListServers::Start();
	Update(2);
	CHECK(connections.empty());
	gunDll.Answer(OWN, ACCEPTED);
	CHECK(CountInConsole("The server is in the list of own.example.org now.") == 1);
	CHECK(*jump != jumpBefore);

	ListServers::Stop();
	CHECK(*function == functionBefore);
	CHECK(*jump == jumpBefore);
	gunDll.Answer(OWN, REFUSED);
	CHECK(TakeConsole().empty());
}
