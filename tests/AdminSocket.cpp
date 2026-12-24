#include "Test.hpp"
#include "Admin/AdminSocket.hpp"

#include <WS2tcpip.h>

constexpr int PORT = 21919;
constexpr int UNICODE_PORT = 21920;

/**
 * @brief Finds the address of a port on this computer.
 * @param port The port.
 * @return The address.
 */
static sockaddr_in GetAddress(int port)
{
	sockaddr_in address {};
	address.sin_family = AF_INET;
	address.sin_port = htons(static_cast<u_short>(port));
	InetPtonA(AF_INET, "127.0.0.1", &address.sin_addr);
	return address;
}

/** @brief Opens the ports for the programs of this computer only, so that Windows does not ask whether its firewall should allow it. */
class OpenSocket
{
	FLHookConfig::Socket settings_ = FLHookConfig::c()->socket;

  public:
	/**
	 * @brief Opens the admin socket.
	 * @param address The address that programs connect to.
	 * @param password The password, which is that of a superadmin.
	 */
	explicit OpenSocket(const std::string& address = "127.0.0.1", const std::wstring& password = L"Secret")
	{
		auto& settings = FLHookConfig::i()->socket;
		settings.bindAddress = address;
		settings.port = PORT;
		settings.wPort = UNICODE_PORT;
		settings.ePort = settings.eWPort = 0;
		settings.passRightsMap = {{password, "superadmin"}};
		(void)TakeConsole();
		AdminSocket::Open();
	}

	/** @brief Closes the admin socket, and goes back to the settings from before. */
	~OpenSocket()
	{
		AdminSocket::Close();
		FLHookConfig::i()->socket = settings_;
	}
	OpenSocket(const OpenSocket&) = delete;
	OpenSocket& operator=(const OpenSocket&) = delete;
};

/** @brief A program that is connected to the admin socket. */
class Program
{
	SOCKET socket_ = socket(AF_INET, SOCK_STREAM, 0);

  public:
	/**
	 * @brief Connects to the admin socket.
	 * @param port The port.
	 */
	explicit Program(int port)
	{
		const auto address = GetAddress(port);
		REQUIRE(connect(socket_, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);
		CHECK(Read() == "Welcome to FLHack, please authenticate\r\n");
	}
	~Program() { closesocket(socket_); }
	Program(const Program&) = delete;
	Program& operator=(const Program&) = delete;

	/**
	 * @brief Waits for up to a second for an answer.
	 * @return The answer, or an empty text.
	 */
	std::string Read() const
	{
		for (int i = 0; i < 100; i++)
		{
			AdminSocket::ProcessCommands();
			ulong size = 0;
			ioctlsocket(socket_, FIONREAD, &size);
			if (size)
			{
				std::string data(size, '\0');
				recv(socket_, data.data(), static_cast<int>(size), 0);
				return data;
			}
			Sleep(10);
		}
		return "";
	}

	/**
	 * @brief Sends a command, and waits for the answer.
	 * @param command The command.
	 * @return The answer.
	 */
	std::string Send(const std::string& command) const
	{
		const std::string line = command + "\r\n";
		send(socket_, line.data(), static_cast<int>(line.size()), 0);
		return Read();
	}
};

TEST_CASE("Admin socket: programs have to log in")
{
	const Player anna(L"Anna");
	const OpenSocket ports;
	const Program program(PORT);
	CHECK(program.Send("serverinfo") == "ERR Please authenticate first\r\n");
	CHECK(program.Send("pass Secret") == "OK\r\n");
	CHECK(program.Send("isonserver Anna") == "onserver=yes\r\nOK\r\n");
}

TEST_CASE("Admin socket: a port that is in use does not close the others")
{
	WSADATA wsa;
	WSAStartup(MAKEWORD(2, 0), &wsa);
	const SOCKET other = socket(AF_INET, SOCK_STREAM, 0);
	const auto address = GetAddress(UNICODE_PORT);
	REQUIRE(::bind(other, reinterpret_cast<const sockaddr*>(&address), sizeof(address)) == 0);

	const OpenSocket ports;
	const auto console = TakeConsole();
	REQUIRE(console.size() == 2);
	CHECK(console[0].ends_with("socket(ascii): listening on 127.0.0.1:21919"));
	CHECK(console[1].ends_with("socket(unicode): can't listen on 127.0.0.1:21920, is this port already in use?"));
	CHECK(Program(PORT).Send("pass Secret") == "OK\r\n");
	closesocket(other);
}

TEST_CASE("Admin socket: no port is open if the address is wrong")
{
	const OpenSocket ports("localhost");
	const auto console = TakeConsole();
	REQUIRE(console.size() == 1);
	CHECK(console[0].ends_with("socket: \"localhost\" is not an address like 127.0.0.1, so no port is open"));
}

TEST_CASE("Admin socket: no port is open as long as the password is the one that everybody knows")
{
	const OpenSocket ports("127.0.0.1", FLHookConfig::Socket {}.passRightsMap.begin()->first);
	const auto console = TakeConsole();
	REQUIRE(console.size() == 1);
	CHECK(console[0].ends_with("socket: change the password SuperSecret in the settings first, because everybody knows it. No port is open"));
}

TEST_CASE("Admin socket: DS Process Manager and DS Account Manager get the answers that they know")
{
	const LoadedPlugin plugin("connection_monitor");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const OpenSocket ports;
	const Program listener(PORT);
	const Program program(PORT);
	listener.Send("pass Secret");
	program.Send("pass Secret");

	CHECK(listener.Send("eventmode") == "OK\r\n");
	anna.Launch();
	CHECK(listener.Read() ==
	    std::format("baseexit char=Anna id={0} base=li01_01_base system=li01\r\nlaunch char=Anna id={0} base=li01_01_base system=li01\r\n", anna.client));
	anna.Say(L"Hello");
	CHECK(listener.Read() == std::format("chat from=Anna id={} type=system text=Hello\r\n", anna.client));

	CHECK(program.Send("serverinfo").starts_with("serverload=0 npcspawn=enabled uptime=0:0:"));
	CHECK(program.Send("getstats") ==
	    std::format("charname=Anna clientid={} loss=0 lag=0 pingfluct=0 saturation=0 txqueue=0\r\n"
	                "charname=Bob clientid={} loss=0 lag=0 pingfluct=0 saturation=0 txqueue=0\r\nOK\r\n",
	        anna.client,
	        bob.client));
	(void)anna.Read();
	CHECK(program.Send("msgu The server restarts in 5 minutes.") == "OK\r\n");
	CHECK(anna.Read() == Lines {L"CONSOLE: The server restarts in 5 minutes."});
	CHECK(program.Send("savechar Anna") == "OK\r\n");

	CHECK(program.Send(std::format("kick$ {}", bob.client)) == "OK\r\n");
	CHECK(program.Send("ban Bob") == "OK\r\n");
	CHECK(program.Send("unban Bob") == "OK\r\n");
	CHECK(program.Send(std::format("kickban$ {}", anna.client)) == "OK\r\n");
	CHECK(program.Send("unban Anna") == "OK\r\n");
}
