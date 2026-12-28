#include "Features/PluginManager.hpp"
#include "Test.hpp"

#include <WS2tcpip.h>
#include <mutex>
#include <thread>

/** @brief What the plugin has sent to Discord. */
struct Request
{
	std::string method;
	std::string path;
	nlohmann::json json;
};

/** @brief Stands in for Discord. It only listens on this computer. */
class FakeDiscord
{
	SOCKET listener = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	std::mutex mutex;
	std::vector<Request> requests;
	std::string answer = "200 OK\r\n\r\n{\"id\": \"77\"}";
	std::thread thread;

	/**
	 * @brief Reads a request, and answers it.
	 * @param connection The connection.
	 */
	void Serve(SOCKET connection)
	{
		std::string text;
		std::array<char, 4096> part {};
		size_t length = std::string::npos;
		while (text.size() < length)
		{
			const int size = recv(connection, part.data(), static_cast<int>(part.size()), 0);
			if (size <= 0)
				break;
			text.append(part.data(), size);
			const auto end = text.find("\r\n\r\n");
			const auto field = text.find("Content-Length: ");
			if (end != std::string::npos && field != std::string::npos)
				length = end + 4 + std::stoul(text.substr(field + 16));
		}

		std::istringstream line(text);
		Request request;
		line >> request.method >> request.path;
		request.json = nlohmann::json::parse(text.substr(std::min(text.find("\r\n\r\n"), text.size())), nullptr, false);

		const std::scoped_lock lock(mutex);
		requests.push_back(request);
		const std::string reply = "HTTP/1.1 " + answer;
		send(connection, reply.data(), static_cast<int>(reply.size()), 0);
	}

  public:
	std::string address;

	FakeDiscord()
	{
		sockaddr_in place {AF_INET};
		inet_pton(AF_INET, "127.0.0.1", &place.sin_addr);
		int size = sizeof(place);
		REQUIRE(bind(listener, reinterpret_cast<sockaddr*>(&place), size) == 0);
		REQUIRE(listen(listener, 5) == 0);
		getsockname(listener, reinterpret_cast<sockaddr*>(&place), &size);
		address = std::format("http://127.0.0.1:{}/hook", ntohs(place.sin_port));
		thread = std::thread([this] {
			for (SOCKET connection = 0; (connection = accept(listener, nullptr, nullptr)) != INVALID_SOCKET;)
			{
				Serve(connection);
				shutdown(connection, SD_SEND);
				closesocket(connection);
			}
		});
	}

	~FakeDiscord()
	{
		closesocket(listener);
		thread.join();
	}
	FakeDiscord(const FakeDiscord&) = delete;
	FakeDiscord& operator=(const FakeDiscord&) = delete;

	/**
	 * @brief Changes what is answered from now on.
	 * @param text The status and the text.
	 */
	void Answer(const std::string& text)
	{
		const std::scoped_lock lock(mutex);
		answer = text;
	}

	/**
	 * @brief Gets what the plugin has sent last.
	 * @return The request, or an empty one if there is none.
	 */
	Request GetLastRequest()
	{
		const std::scoped_lock lock(mutex);
		return requests.empty() ? Request() : std::exchange(requests, {}).back();
	}

	/**
	 * @brief Lets the time of the server go on until the plugin has sent something.
	 * @return The request. It is empty if the plugin has sent nothing for some minutes.
	 */
	Request WaitForRequest()
	{
		for (int i = 0; i < 20; i++)
		{
			Wait(60);
			Sleep(25); // the plugin sends in the background, which needs real time
			if (auto request = GetLastRequest(); !request.method.empty())
				return request;
		}
		return {};
	}
};

TEST_CASE("Server Status: the file lists the players, whatever letters there are in the names")
{
	const LoadedPlugin plugin("server_status", R"({"file": "status.json"})");
	const Player bjoern(L"Bj\u00F6rn \"B\"");
	uint& system = Players[bjoern.client].systemId;
	const uint newYork = std::exchange(system, CreateID("li03"));
	const Player anna(L"Anna");
	system = newYork; // The game still has the player in the list of this system. It crashes later if it can't remove them from there when they leave.

	std::ifstream file("status.json");
	const auto status = nlohmann::json::parse(file, nullptr, false);
	REQUIRE(status.contains("players"));
	REQUIRE(status["players"].size() == 2);
	const auto& player = status["players"][0];
	CHECK(player["name"] == "Bj\xC3\xB6rn \"B\"");
	CHECK(player["ship"] == "Starflier");
	CHECK(player["system"] == "K\xC3\xB6ln");
	CHECK(player["rank"] == "1");
	CHECK(player["group"] == "None");
}

TEST_CASE("Server Status: the folder of the file is created, whatever letters there are in its name")
{
	const std::filesystem::path folder = L"K\u00F6ln \u0416";
	std::filesystem::remove_all(folder);
	const LoadedPlugin plugin("server_status", R"({"file": "K\u00F6ln \u0416/status.json"})");
	const Player anna(L"Anna");

	std::ifstream file(folder / "status.json");
	const auto status = nlohmann::json::parse(file, nullptr, false);
	REQUIRE(status.contains("players"));
	CHECK(status["players"].size() == 1);
	file.close();
	std::filesystem::remove_all(folder);
}

TEST_CASE("Server Status: Discord shows who is online")
{
	FakeDiscord discord;
	const auto getText = [](const Request& request) {
		return request.json["embeds"][0]["description"].get<std::string>();
	};
	{
		const LoadedPlugin plugin("server_status", std::format(R"({{"discordWebhook": "{}", "discordTitle": "Test"}})", discord.address));
		const Player anna(L"Anna_*");
		const auto first = discord.WaitForRequest();
		CHECK(first.method == "POST");
		CHECK(first.path == "/hook?wait=true");
		CHECK(first.json["embeds"][0]["title"] == "Test");
		CHECK(first.json["allowed_mentions"]["parse"].empty());
		CHECK(getText(first).starts_with("1 of "));
		CHECK(getText(first).find("**Anna\\_\\*** \u2013 Starflier\n") != std::string::npos);

		CallPluginsBefore<void>(HookedCall::IServerImpl__Shutdown);
		const auto last = discord.WaitForRequest();
		CHECK(last.path == "/hook/messages/77");
	}

	// The same message is changed after a restart
	const LoadedPlugin plugin("server_status", std::format(R"({{"discordWebhook": "{}", "discordShowSystems": true}})", discord.address));
	const Player bob(L"Bob");
	const auto second = discord.WaitForRequest();
	CHECK(second.method == "PATCH");
	CHECK(second.path == "/hook/messages/77");
	CHECK(getText(second).find("**Bob** \u2013 Starflier, New York\n") != std::string::npos);

	discord.Answer("404 Not Found\r\n\r\n{}"); // somebody has deleted the message
	(void)discord.WaitForRequest();
	discord.Answer("200 OK\r\n\r\n{\"id\": \"78\"}");
	CHECK(discord.WaitForRequest().method == "POST");
	CHECK(discord.WaitForRequest().path == "/hook/messages/78");

	(void)TakeConsole();
	discord.Answer("500 Internal Server Error\r\n\r\n");
	for (int i = 0; i < 3; i++)
		CHECK(discord.WaitForRequest().method == "PATCH");
	CHECK(std::ranges::count_if(TakeConsole(), [](const auto& line) { return line.find("Discord can't be reached (error 500)") != std::string::npos; }) == 1);

	discord.Answer("200 OK\r\n\r\n{}");
	(void)discord.WaitForRequest();
	CallPluginsBefore<void>(HookedCall::IServerImpl__Shutdown); // waits for the answer
	CHECK(getText(discord.GetLastRequest()).starts_with("The server is offline."));

	discord.Answer("401 Unauthorized\r\n\r\n{}");
	(void)discord.WaitForRequest();
	CHECK(discord.WaitForRequest().method.empty());
	CHECK(
	    std::ranges::count_if(TakeConsole(), [](const auto& line) { return line.find("does not accept the webhook (error 401)") != std::string::npos; }) == 1);
}
