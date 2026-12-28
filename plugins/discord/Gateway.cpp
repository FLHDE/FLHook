// The permanent connection to Discord, which is called gateway there: https://docs.discord.com/developers/events/gateway
// Only this thread uses it. The waiting happens in Internet.cpp and WebSocket.cpp.

#include "Discord.hpp"

namespace Plugins::Discord
{
	/** @brief What a message on the connection is about. The numbers are those of Discord. */
	enum class Operation
	{
		Event = 0,
		Heartbeat = 1,
		LogIn = 2,
		ShowStatus = 3,
		Resume = 6,
		Reconnect = 7,
		InvalidSession = 9,
		Hello = 10,
		HeartbeatAnswer = 11,
	};

	/** @brief Why a connection is closed, as far as it matters here. The numbers are those of Discord. */
	enum CloseCode : ushort
	{
		COMING_BACK = 4000, // the bot says this itself. After 1000 it would be offline at once, and miss what happens until it is back.
		WRONG_TOKEN = 4004,
		WRONG_EVENT = 4007,
		SESSION_TIMED_OUT = 4009,
		WRONG_SHARD = 4010,
		SECRET_INTENT = 4014,
	};

	/**
	 * @brief Sends something on the connection.
	 * @param operation What it is about.
	 * @param data The rest.
	 */
	static void Send(Operation operation, const nlohmann::json& data)
	{
		const nlohmann::json message = {{"op", static_cast<int>(operation)}, {"d", data}};
		global->connection.socket->Send(message.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace));
	}

	/** @brief Sends a request to Discord. */
	void SendRequest(const std::string& method, const std::string& path, const nlohmann::json& json, const std::function<void(const Answer&)>& handler)
	{
		const auto text = json.is_null() ? "" : json.dump(-1, ' ', false, nlohmann::json::error_handler_t::replace);
		global->requests.push_back({SendJson(method, global->config.address + path, global->config.token, text), handler});
	}

	/** @brief Handles the answers that have arrived. */
	static void ReadAnswers()
	{
		// The handlers can send new requests
		std::vector<PendingRequest> answered;
		std::erase_if(global->requests, [&answered](PendingRequest& request) {
			if (request.answer.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
				return false;
			answered.push_back(std::move(request));
			return true;
		});
		for (auto& request : answered)
			request.handler(request.answer.get());
	}

	/**
	 * @brief Gives up, because it would not work the next time either.
	 * @param reason What the admin has to do.
	 */
	static void GiveUp(const std::string& reason)
	{
		Disconnect();
		global->isRefused = true;
		Console::ConErr("Discord: " + reason);
	}

	/** @brief Closes the connection, and tries it again after a while. The more often it fails, the longer that is, because Discord blocks a bot otherwise. */
	static void TryAgainLater()
	{
		constexpr mstime FIRST_DELAY = 5'000;
		constexpr mstime LONGEST_DELAY = 300'000;
		constexpr uint FAILURES_UNTIL_WARNING = 3; // Discord closes the connections of all bots from time to time

		global->connection = {};
		global->nextAttempt = Hk::Time::GetUnixMiliseconds() + std::min(FIRST_DELAY << std::min(global->failures, 10u), LONGEST_DELAY);
		if (++global->failures == FAILURES_UNTIL_WARNING)
			Console::ConWarn("Discord: the bot can't connect to Discord. It tries it again from time to time.");
	}

	/**
	 * @brief Reads the address of the connection, which Discord can change.
	 * @param answer The answer of Discord.
	 */
	static void ReadAddress(const Answer& answer)
	{
		constexpr uint OK = 200;
		constexpr uint UNAUTHORIZED = 401;

		global->connection.isAskingForAddress = false;
		if (answer.status == UNAUTHORIZED)
		{
			GiveUp("the token is wrong. Please check it in the settings.");
			return;
		}

		const auto json = nlohmann::json::parse(answer.text, nullptr, false);
		if (answer.status == OK && json.is_object() && json.contains("url") && json["url"].is_string())
			global->session.address = json["url"].get<std::string>();
		else
			TryAgainLater();
	}

	/** @brief Starts to connect. */
	static void Connect()
	{
		auto& connection = global->connection;
		if (connection.isAskingForAddress || Hk::Time::GetUnixMiliseconds() < global->nextAttempt)
			return;

		auto address = global->session.address;
		if (address.empty())
		{
			connection.isAskingForAddress = true;
			SendRequest("GET", "/gateway/bot", nullptr, ReadAddress);
			return;
		}

		if (address.ends_with('/'))
			address.pop_back();
		connection.socket = std::make_unique<WebSocket>(address + "/?v=10&encoding=json");
	}

	/** @brief Tells Discord that the bot is still there. */
	static void SendHeartbeat()
	{
		auto& connection = global->connection;
		const auto& lastEvent = global->session.lastEvent;
		Send(Operation::Heartbeat, lastEvent ? nlohmann::json(*lastEvent) : nlohmann::json());
		connection.nextHeartbeat = Hk::Time::GetUnixMiliseconds() + connection.heartbeatInterval;
	}

	/**
	 * @brief Describes the status of the bot.
	 * @return The JSON for Discord.
	 */
	static nlohmann::json DescribeStatus()
	{
		auto& status = global->connection.shownStatus;
		status = GetStatus();
		auto activities = nlohmann::json::array();
		if (!status.empty())
			activities.push_back({{"name", WStringToUtf8(status)}, {"type", 0}}); // plays a game with this name
		return {{"since", nullptr}, {"activities", activities}, {"status", "online"}, {"afk", false}};
	}

	/**
	 * @brief Discord has said hello, so the bot logs in, or goes on where the connection was interrupted.
	 * @param hello What Discord has said.
	 */
	static void LogIn(const nlohmann::json& hello)
	{
		auto& connection = global->connection;
		connection.heartbeatInterval = std::max<mstime>(hello.at("heartbeat_interval").get<mstime>(), 1000);
		// Not all bots should do this at the same time after Discord had a problem
		connection.nextHeartbeat =
		    Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(static_cast<float>(connection.heartbeatInterval) * Hk::Math::RandomFloat(0, 1));

		const auto& [id, address, lastEvent] = global->session;
		if (!id.empty())
		{
			Send(Operation::Resume, {{"token", global->config.token}, {"session_id", id}, {"seq", lastEvent.value_or(0)}});
			return;
		}
		// What the bot wants to know. It gets its commands anyway.
		constexpr int MESSAGES = 1 << 9;
		constexpr int TEXT_OF_MESSAGES = 1 << 15; // has to be switched on in the Developer Portal too
		Send(Operation::LogIn,
		    {
		        {"token", global->config.token},
		        {"intents", global->config.chatChannel.empty() ? 0 : MESSAGES | TEXT_OF_MESSAGES},
		        {"properties", {{"os", "windows"}, {"browser", "FLHook"}, {"device", "FLHook"}}},
		        {"presence", DescribeStatus()},
		    });
	}

	/**
	 * @brief Reads an event.
	 * @param name What has happened.
	 * @param data What Discord tells about it.
	 */
	static void ReadEvent(const std::string& name, const nlohmann::json& data)
	{
		auto& connection = global->connection;
		if (name == "READY")
		{
			global->session.id = data.at("session_id").get<std::string>();
			global->session.address = data.at("resume_gateway_url").get<std::string>();
			global->applicationId = data.at("application").at("id").get<std::string>();
			connection.readyTime = Hk::Time::GetUnixMiliseconds();
			Console::ConInfo(std::format("Discord: the bot {} is online", data.at("user").at("username").get<std::string>()));
			RegisterCommands();
		}
		else if (name == "RESUMED")
			connection.readyTime = Hk::Time::GetUnixMiliseconds();
		else if (name == "INTERACTION_CREATE")
			AnswerCommand(data);
		else if (name == "MESSAGE_CREATE")
			ReadChat(data);
	}

	/**
	 * @brief Reads something that Discord has sent.
	 * @param message The message.
	 */
	static void ReadMessage(const nlohmann::json& message)
	{
		const auto data = message.value("d", nlohmann::json()); // not everything has it
		switch (static_cast<Operation>(message.at("op").get<int>()))
		{
			case Operation::Event:
				global->session.lastEvent = message.at("s").get<int64>();
				ReadEvent(message.at("t").get<std::string>(), data);
				break;
			case Operation::Heartbeat:
				SendHeartbeat();
				break;
			case Operation::Reconnect:
				global->connection.socket->Close(COMING_BACK);
				TryAgainLater();
				break;
			case Operation::InvalidSession:
				if (!data.is_boolean() || !data.get<bool>())
					global->session = {};
				TryAgainLater();
				break;
			case Operation::Hello:
				LogIn(data);
				break;
			case Operation::HeartbeatAnswer:
				global->connection.isHeartbeatAnswered = true;
				break;
			default:
				break;
		}
	}

	/**
	 * @brief The connection has ended. That is normal from time to time.
	 * @param code Why Discord has closed it, or 0.
	 */
	static void HandleEnd(uint code)
	{
		if (code == WRONG_TOKEN)
		{
			GiveUp("the token is wrong. Please check it in the settings.");
			return;
		}
		if (code == SECRET_INTENT)
		{
			GiveUp(
			    "the bot is not allowed to read messages. Switch on the Message Content Intent on the page Bot of the Developer Portal, or empty the setting "
			    "chatChannel.");
			return;
		}
		if (code >= WRONG_SHARD && code < SECRET_INTENT)
		{
			GiveUp(std::format("the bot is not allowed to connect (reason {}).", code));
			return;
		}

		// The address could be the reason too if there was not even a hello
		if (code == WRONG_EVENT || code == SESSION_TIMED_OUT || !global->connection.heartbeatInterval)
			global->session = {};
		TryAgainLater();
	}

	/** @brief Sends the heartbeats, and ends the connection if Discord does not answer them. */
	static void KeepAlive()
	{
		auto& connection = global->connection;
		if (!connection.heartbeatInterval || Hk::Time::GetUnixMiliseconds() < connection.nextHeartbeat)
			return;

		if (!connection.isHeartbeatAnswered)
		{
			connection.socket->Close(COMING_BACK);
			TryAgainLater();
			return;
		}
		connection.isHeartbeatAnswered = false;
		SendHeartbeat();
	}

	/** @brief Updates what is shown below the name of the bot. */
	static void UpdateStatus()
	{
		constexpr mstime PAUSE = 10'000; // Discord doesn't allow this too often
		constexpr mstime LONG_TIME = 300'000;

		auto& connection = global->connection;
		const auto now = Hk::Time::GetUnixMiliseconds();
		if (!connection.readyTime)
			return;

		if (now > connection.readyTime + LONG_TIME)
			global->failures = 0;
		if (now < connection.nextStatusTime || GetStatus() == connection.shownStatus)
			return;

		connection.nextStatusTime = now + PAUSE;
		Send(Operation::ShowStatus, DescribeStatus());
	}

	/** @brief Goes on with the connection to Discord. */
	void UpdateGateway()
	{
		if (global->config.token.empty() || global->isRefused)
			return;

		ReadAnswers();
		if (!global->connection.socket)
		{
			if (!global->isRefused)
				Connect();
			return;
		}

		const bool isClosed = global->connection.socket->IsClosed(); // before reading, or something could arrive in between
		const uint closeCode = global->connection.socket->GetCloseCode();
		for (const auto& text : global->connection.socket->Receive())
		{
			try
			{
				ReadMessage(nlohmann::json::parse(text));
			}
			catch (const nlohmann::json::exception& error)
			{
				Console::ConWarn(std::format("Discord: a message could not be read: {}", error.what()));
			}
			if (!global->connection.socket)
				return;
		}

		if (isClosed)
		{
			HandleEnd(closeCode);
			return;
		}
		KeepAlive();
		if (global->connection.socket)
			UpdateStatus();
	}

	/** @brief Takes the bot offline, and forgets everything about the connection. */
	void Disconnect()
	{
		global->connection = {};
		global->session = {};
		global->requests.clear();
		global->outboxes.clear();
		global->nextAttempt = 0;
		global->failures = 0;
		global->isRefused = false;
	}
} // namespace Plugins::Discord
