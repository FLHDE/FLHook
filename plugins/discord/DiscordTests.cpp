#include "Discord.hpp"
#include "FakeWebServer.hpp"
#include "Features/PluginManager.hpp"

using Plugins::Discord::DiscordCommunicator;

/**
 * @brief Counts how often a text was written to the console since the last time.
 * @param text The text.
 * @return The number of lines with it.
 */
static size_t CountInConsole(const std::string& text)
{
	return std::ranges::count_if(TakeConsole(), [&text](const std::string& line) { return line.find(text) != std::string::npos; });
}

/** @brief Stands in for Discord. It is only on this computer, so the tests never talk to the real one. */
class FakeDiscord : public FakeWebServer
{
  public:
	FakeDiscord()
	{
		SetAnswer("GET /gateway/bot", std::format("200 OK\r\n\r\n{{\"url\": \"{}\"}}", GetAddress("ws")));
		SetAnswer("POST /applications", "201 Created\r\n\r\n{}");
	}

	/**
	 * @brief Creates the settings of the plugin.
	 * @param more More settings.
	 * @return The JSON.
	 */
	std::string GetSettings(const std::string& more = "") const { return std::format(R"({{"token": "secret", "address": "{}"{}}})", GetAddress(), more); }

	/**
	 * @brief Waits until the bot has sent something on its connection.
	 * @param operation What it is about.
	 * @return The rest, or nothing if it was not sent.
	 */
	nlohmann::json WaitForMessage(int operation)
	{
		const auto request = WaitFor([operation](const WebRequest& candidate) {
			const auto json = candidate.GetJson();
			return candidate.method == "socket" && json.is_object() && json["op"] == operation;
		});
		return request.text.empty() ? nlohmann::json() : request.GetJson()["d"];
	}

	/**
	 * @brief Waits for a heartbeat that names the last event. The time of the first one is random, so it can also come before the bot knows of an event. That
	 * one is only answered.
	 * @return Whether it was sent.
	 */
	bool WaitForHeartbeat()
	{
		if (WaitForMessage(1) == 1)
			return true;
		Send(R"({"op": 11})");
		return WaitForMessage(1) == 1;
	}

	/** @brief Waits until the bot has connected, and says hello. */
	void Greet()
	{
		REQUIRE(WaitFor([](const WebRequest& request) { return request.text == "open"; }).method == "socket");
		Send(R"({"op": 10, "d": {"heartbeat_interval": 41250}})");
	}

	/**
	 * @brief Lets the bot log in.
	 * @return What it has sent.
	 */
	nlohmann::json LogIn()
	{
		Greet();
		const auto login = WaitForMessage(2);
		Send(std::format(R"({{"op": 0, "s": 1, "t": "READY", "d": {{"session_id": "abc", "resume_gateway_url": "{}/again/",
			"application": {{"id": "77"}}, "user": {{"username": "Test Bot"}}}}}})",
		    GetAddress("ws")));
		return login;
	}
};

TEST_CASE("Discord: the bot shows how many players are online")
{
	const Player anna(L"Anna");
	FakeDiscord discord;
	const LoadedPlugin plugin("discord", discord.GetSettings());

	const auto question = discord.WaitFor("GET", "/gateway/bot");
	CHECK(question.headers.find("Authorization: Bot secret\r\n") != std::string::npos);
	CHECK(question.headers.find("User-Agent: DiscordBot (") != std::string::npos);

	const auto login = discord.LogIn();
	CHECK(login["token"] == "secret");
	CHECK(login["intents"] == 0);
	const auto max = Players.GetMaxPlayerCount();
	CHECK(login["presence"]["activities"][0]["name"] == std::format("with 1/{} players", max));
	CHECK(login["presence"]["activities"][0]["type"] == 0);
	CHECK(login["presence"]["status"] == "online");

	const Player bob(L"Bob");
	CHECK(discord.WaitForMessage(3)["activities"][0]["name"] == std::format("with 2/{} players", max));
	Wait(30);
	CHECK_FALSE(discord.Take([](const WebRequest& request) { return request.text.find("activities") != std::string::npos; })); // nothing has changed
	CHECK(CountInConsole("the bot Test Bot is online") == 1);
}

TEST_CASE("Discord: /online lists the players")
{
	const Player anna(L"Anna");
	const Player star(L"*@everyone_B\u00F6*");
	FakeDiscord discord;
	const LoadedPlugin plugin("discord", discord.GetSettings(R"(, "title": "K\u00F6ln", "showSystems": true)"));
	discord.LogIn();

	const auto command = discord.WaitFor("POST", "/applications/77/commands").GetJson();
	CHECK(command["name"] == "online");
	CHECK(command["type"] == 1);

	discord.Send(R"({"op": 0, "s": 2, "t": "INTERACTION_CREATE", "d": {"id": "5", "token": "xyz", "type": 2, "data": {"name": "online"}}})");
	const auto answer = discord.WaitFor("POST", "/interactions/5/xyz/callback").GetJson();
	CHECK(answer["type"] == 4);
	const auto& embed = answer["data"]["embeds"][0];
	CHECK(embed["title"] == "K\xC3\xB6ln");
	const auto text = embed["description"].get<std::string>();
	CHECK(text.starts_with(std::format("Players: 2 of {}\n\n**Anna**", Players.GetMaxPlayerCount())));
	CHECK(text.find("Starflier, New York\n") != std::string::npos);
	CHECK(text.find("**\\*\\@everyone\\_B\xC3\xB6\\***") != std::string::npos);

	// Other commands belong to somebody else
	discord.Send(R"({"op": 0, "s": 3, "t": "INTERACTION_CREATE", "d": {"id": "6", "token": "xyz", "type": 2, "data": {"name": "other"}}})");
	CHECK(discord.WaitFor("POST", "/interactions/6").method.empty());
}

TEST_CASE("Discord: the bot stays online")
{
	FakeDiscord discord;
	const LoadedPlugin plugin("discord", discord.GetSettings());
	discord.LogIn();

	SUBCASE("It sends a heartbeat regularly")
	{
		CHECK(discord.WaitForHeartbeat());
		discord.Send(R"({"op": 11})");
		Wait(1);
		Sleep(50);
		CHECK(discord.WaitForHeartbeat());
		CHECK(discord.CountWebSockets() == 1);
	}

	SUBCASE("It also sends one if Discord asks for it")
	{
		discord.Send(R"({"op": 1, "d": null})");
		CHECK(discord.WaitForHeartbeat());
	}

	SUBCASE("It connects again if Discord does not answer, and goes on where it was")
	{
		CHECK(discord.WaitForHeartbeat());
		REQUIRE(discord.WaitFor([](const WebRequest& request) { return request.text == "close 4000"; }).path == "/?v=10&encoding=json");
		REQUIRE(discord.WaitFor("socket", "/again/?v=10&encoding=json").text == "open");
	}

	SUBCASE("It goes on where it was if Discord wants it to connect again, or if the connection breaks")
	{
		SUBCASE("")
		{
			discord.Send(R"({"op": 7, "d": null})");
		}
		SUBCASE("")
		{
			discord.Close(0);
		}
		SUBCASE("")
		{
			discord.Close(4000);
		}
		discord.Greet();
		const auto resume = discord.WaitForMessage(6);
		CHECK(resume["token"] == "secret");
		CHECK(resume["session_id"] == "abc");
		CHECK(resume["seq"] == 1);

		// Discord may have forgotten the bot
		discord.Send(R"({"op": 9, "d": false})");
		discord.Greet();
		CHECK(discord.WaitForMessage(2)["token"] == "secret");
	}
	CHECK(CountInConsole("can't connect") == 0);
}

TEST_CASE("Discord: the bot does not try again if it is refused, until the settings change")
{
	FakeDiscord discord;
	discord.SetAnswer("GET /gateway/bot", "401 Unauthorized\r\n\r\n{}");
	const LoadedPlugin plugin("discord", discord.GetSettings());
	CHECK(discord.WaitFor("GET", "/gateway/bot").method == "GET");
	CHECK(discord.WaitFor("GET", "/gateway/bot").method.empty());
	const auto console = TakeConsole();
	CHECK(std::ranges::count_if(console, [](const std::string& line) { return line.find("the token is wrong") != std::string::npos; }) == 1);
	CHECK(std::ranges::none_of(console, [](const std::string& line) { return line.find("secret") != std::string::npos; }));

	discord.SetAnswer("GET /gateway/bot", std::format("200 OK\r\n\r\n{{\"url\": \"{}/\"}}", discord.GetAddress("ws")));
	plugin.ChangeSettings(discord.GetSettings());
	REQUIRE(discord.WaitFor("socket", "/?v=10&encoding=json").text == "open");
	discord.Close(4004);
	CHECK(discord.WaitFor("GET", "/gateway/bot").method.empty());
	CHECK(CountInConsole("the token is wrong") == 1);
}

TEST_CASE("Discord: the bot waits longer each time if Discord can't be reached")
{
	FakeDiscord discord;
	discord.SetAnswer("GET /gateway/bot", "503 Service Unavailable\r\n\r\n");
	const LoadedPlugin plugin("discord", discord.GetSettings());
	int attempts = 0;
	for (int second = 0; second < 600; second++)
	{
		Wait(1);
		if (second % 5 == 0)
			Sleep(10);
		if (discord.Take([](const WebRequest& request) { return request.method == "GET"; }))
			attempts++;
	}
	CHECK(attempts >= 5);
	CHECK(attempts <= 8);
	CHECK(CountInConsole("can't connect to Discord") == 1);
}

TEST_CASE("Discord: other plugins can write into channels")
{
	FakeDiscord discord;
	discord.SetAnswer("POST /channels/42/messages", "200 OK\r\n\r\n{}");
	const LoadedPlugin plugin("discord", discord.GetSettings());
	const auto* communicator = static_cast<DiscordCommunicator*>(PluginCommunicator::ImportPluginCommunicator(DiscordCommunicator::pluginName));
	REQUIRE(communicator);
	CHECK_FALSE(communicator->Write("../42", L"Hello"));

	SUBCASE("The lines are joined")
	{
		CHECK(communicator->Write("42", communicator->Escape(L"*B\u00F6*") + L" is **here**"));
		CHECK(communicator->Write("42", L"@everyone"));
		const auto message = discord.WaitFor("POST", "/channels/42/messages").GetJson();
		CHECK(message["content"] == "\\*B\xC3\xB6\\* is **here**\n@everyone");
		CHECK(message["allowed_mentions"]["parse"].empty());
	}

	SUBCASE("Long texts are divided")
	{
		CHECK(communicator->Write("42", std::wstring(2500, L'a')));
		CHECK(discord.WaitFor("POST", "/channels/42/messages").GetJson()["content"].get<std::string>().size() == 2000);
		CHECK(discord.WaitFor("POST", "/channels/42/messages").GetJson()["content"].get<std::string>().size() == 500);
	}

	SUBCASE("The bot waits if it writes too much, or if Discord has a problem")
	{
		SUBCASE("")
		{
			discord.SetAnswer("POST /channels/42/messages", "429 Too Many Requests\r\n\r\n{\"retry_after\": 12.5}");
		}
		SUBCASE("")
		{
			discord.SetAnswer("POST /channels/42/messages", "502 Bad Gateway\r\n\r\n");
		}
		CHECK(communicator->Write("42", L"Hello"));
		CHECK(discord.WaitFor("POST", "/channels/42/messages").GetJson()["content"] == "Hello");
		Sleep(50);
		discord.SetAnswer("POST /channels/42/messages", "200 OK\r\n\r\n{}");
		Wait(8);
		Sleep(50);
		CHECK_FALSE(discord.Take([](const WebRequest& request) { return request.path == "/channels/42/messages"; }));
		CHECK(discord.WaitFor("POST", "/channels/42/messages").GetJson()["content"] == "Hello");
	}

	SUBCASE("The console tells once if the bot may not write there")
	{
		discord.SetAnswer("POST /channels/42/messages", "403 Forbidden\r\n\r\n{}");
		CHECK(communicator->Write("42", L"Hello"));
		CHECK(discord.WaitFor("POST", "/channels/42/messages").method == "POST");
		Sleep(50);
		Wait(1);
		CHECK(CountInConsole("can't write into the channel 42 (error 403)") == 1);
		CHECK(communicator->Write("42", L"Hello"));
		CHECK(discord.WaitFor("POST", "/channels/42/messages").method == "POST");
		Sleep(50);
		Wait(1);
		CHECK(CountInConsole("can't write") == 0);
	}
}

TEST_CASE("Discord: without a token, the plugin does nothing")
{
	FakeDiscord discord;
	const LoadedPlugin plugin("discord", std::format(R"({{"address": "{}"}})", discord.GetAddress()));
	CHECK(CountInConsole("the setting token is empty") >= 1);
	CHECK(discord.WaitFor("GET", "/").method.empty());
	const auto* communicator = static_cast<DiscordCommunicator*>(PluginCommunicator::ImportPluginCommunicator(DiscordCommunicator::pluginName));
	REQUIRE(communicator);
	CHECK_FALSE(communicator->Write("42", L"Hello"));
}

TEST_CASE("Discord: the bot is offline as soon as the plugin is unloaded, and the server does not wait for it")
{
	FakeDiscord discord;
	{
		const LoadedPlugin plugin("discord", discord.GetSettings());
		discord.LogIn();
		Wait(2);
	}
	CHECK(discord.Take([](const WebRequest& request) { return request.text == "close 1000"; }));
	CHECK_FALSE(GetModuleHandle("discord.dll"));
}

TEST_CASE("Discord: the players never wait for Discord")
{
	// Somebody takes the connection, but never says anything
	const SOCKET silent = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	sockaddr_in place {AF_INET};
	place.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
	int size = sizeof(place);
	REQUIRE(bind(silent, reinterpret_cast<sockaddr*>(&place), size) == 0);
	REQUIRE(listen(silent, 5) == 0);
	getsockname(silent, reinterpret_cast<sockaddr*>(&place), &size);

	const auto start = GetTickCount64();
	{
		const LoadedPlugin plugin("discord", std::format(R"({{"token": "secret", "address": "http://127.0.0.1:{}"}})", ntohs(place.sin_port)));
		Wait(5);
		CHECK(GetTickCount64() - start < 1000);
	}
	const auto end = GetTickCount64();
	CHECK(end - start < 5000);
	closesocket(silent); // ends the thread that is still waiting
	Sleep(200);
}

TEST_CASE("Discord: the players and a channel can read each other")
{
	FakeDiscord discord;
	discord.SetAnswer("POST /channels/42/messages", "200 OK\r\n\r\n{}");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const LoadedPlugin plugin("discord", discord.GetSettings(R"(, "chatChannel": "42")"));
	CHECK(discord.LogIn()["intents"] == 33280); // messages, and their text
	const auto isMessage = [](const WebRequest& request) {
		return request.path == "/channels/42/messages";
	};

	SUBCASE("From the game to Discord")
	{
		anna.Say(L"To the system");
		anna.Say(L"/g To the group");
		anna.Say(L"/l To those nearby");
		RunAsAdmin(L"msgu From an admin");
		CHECK(anna.Say(L"/u *Hello* @everyone") == Lines {L"Anna: *Hello* @everyone"});
		CHECK(discord.WaitFor(isMessage).GetJson()["content"] == "**Anna**: \\*Hello\\* \\@everyone");

		FLHookConfig::Get()->messages.defaultChat = FLHookConfig::ChatRange::Universe;
		anna.Say(L"Normal chat");
		FLHookConfig::Get()->messages.defaultChat = FLHookConfig::ChatRange::System;
		CHECK(discord.WaitFor(isMessage).GetJson()["content"] == "**Anna**: Normal chat");
	}

	SUBCASE("From Discord to the game")
	{
		int number = 1;
		const auto write = [&](const std::string& author, const std::string& rest) {
			discord.Send(std::format(
			    R"({{"op": 0, "s": {}, "t": "MESSAGE_CREATE", "d": {{"author": {{"id": "1", "username": "carl"{}}}, {}}}}})", ++number, author, rest));
			Sleep(50);
			Wait(1);
			return anna.Read();
		};
		CHECK(write("", R"("channel_id": "42", "content": "Hello & <b>")") == Lines {L"[Discord] carl: Hello & <b>"});
		CHECK(write(R"(, "global_name": "Carl")", R"("channel_id": "42", "content": "Hello")") == Lines {L"[Discord] Carl: Hello"});
		CHECK(write(R"(, "global_name": "Carl")", R"("member": {"nick": "K\u00F6nig"}, "channel_id": "42", "type": 19, "content": "Hello")") ==
		    Lines {L"[Discord] K\u00F6nig: Hello"});
		CHECK(write("", R"("channel_id": "42", "content": "<@7> <@!8>\n\n<:smile:123> <@&5> <#6> \ud83d\ude00 end",
			"mentions": [{"id": "7", "username": "dora"}, {"id": "8", "username": "emil", "member": {"nick": "Emil"}}])") ==
		    Lines {L"[Discord] carl: @dora @Emil :smile: @role #channel end"});
		const auto shortened = write("", std::format(R"("channel_id": "42", "content": "{}")", std::string(2000, 'a')));
		CHECK(shortened == Lines {L"[Discord] carl: " + std::wstring(300, L'a') + L"..."});

		CHECK(write("", R"("channel_id": "43", "content": "Another channel")").empty());
		CHECK(write(R"(, "bot": true)", R"("channel_id": "42", "content": "Another bot")").empty());
		CHECK(write("", R"("channel_id": "42", "type": 7, "content": "")").empty());
		CHECK(write("", R"("channel_id": "42", "content": "\ud83d\ude00")").empty());

		bob.Read();
		bob.Say(L"/ignore tag [discord]");
		CHECK(write("", R"("channel_id": "42", "content": "Hello")").size() == 1);
		CHECK(bob.Read().empty());
		anna.Say(L"/set universechat off");
		CHECK(write("", R"("channel_id": "42", "content": "Hello")").empty());
	}
	CHECK_FALSE(discord.Take(isMessage));
}

TEST_CASE("Discord: the console tells what is missing for the chat")
{
	FakeDiscord discord;
	SUBCASE("The bot is not allowed to read messages")
	{
		const LoadedPlugin plugin("discord", discord.GetSettings(R"(, "chatChannel": "42")"));
		REQUIRE(discord.WaitFor("socket", "/").text == "open");
		discord.Close(4014);
		CHECK(discord.WaitFor("GET", "/gateway/bot").method.empty());
		CHECK(CountInConsole("Switch on the Message Content Intent") == 1);
	}
	SUBCASE("It is not the ID of a channel")
	{
		const LoadedPlugin plugin("discord", discord.GetSettings(R"(, "chatChannel": "chat")"));
		CHECK(CountInConsole("has to be the ID of the channel") >= 1);
		CHECK(discord.LogIn()["intents"] == 0);
	}
}
