#pragma once

#include "Test.hpp"

#include <functional>
#include <mutex>
#include <thread>

/** @brief What somebody has sent to the web server of a test. */
struct WebRequest
{
	std::string method; // or "socket" for a text on a web socket
	std::string path;
	std::string headers;
	std::string text;

	/**
	 * @brief Reads the text.
	 * @return The JSON. If it is none, it is empty.
	 */
	nlohmann::json GetJson() const { return nlohmann::json::parse(text, nullptr, false); }
};

/** @brief A web server that only listens on this computer. It takes requests and web sockets, and remembers all that it gets. */
class FakeWebServer
{
	SOCKET listener_ = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
	std::string port_;
	std::mutex mutex_; // for everything below
	std::map<std::string, std::string> answers_;
	std::vector<WebRequest> requests_;
	std::set<SOCKET> connections_;
	std::vector<SOCKET> webSockets_;
	std::vector<std::thread> threads_;

	/**
	 * @brief Talks to somebody who has connected.
	 * @param connection The connection.
	 */
	void Serve(SOCKET connection);

	/**
	 * @brief Reads what arrives on a web socket until it is closed.
	 * @param connection The connection.
	 * @param path The path that was asked for.
	 */
	void ServeWebSocket(SOCKET connection, const std::string& path);

	/**
	 * @brief Finds the answer to a request.
	 * @param request The request.
	 * @return What the test has set for it, or an empty JSON object.
	 */
	std::string FindAnswer(const WebRequest& request);

  public:
	FakeWebServer();
	~FakeWebServer();
	FakeWebServer(const FakeWebServer&) = delete;
	FakeWebServer& operator=(const FakeWebServer&) = delete;

	/**
	 * @brief Finds the address of the server.
	 * @param protocol "http" or "ws".
	 * @return The address, without a slash at the end.
	 */
	std::string GetAddress(const std::string& protocol = "http") const { return std::format("{}://127.0.0.1:{}", protocol, port_); }

	/**
	 * @brief Decides what is answered from now on.
	 * @param request The method and the start of the path, for example "GET /gateway".
	 * @param answer The status and the text, for example "200 OK\r\n\r\n{}".
	 */
	void SetAnswer(const std::string& request, const std::string& answer);

	/**
	 * @brief Finds the first request of a kind that nobody has asked for yet, and forgets all before it.
	 * @param isWanted Whether it is the right one.
	 * @return The request, or nothing if there was none.
	 */
	std::optional<WebRequest> Take(const std::function<bool(const WebRequest&)>& isWanted);

	/**
	 * @brief Lets the time of the server go on until there is a request of a kind.
	 * @param isWanted Whether it is the right one.
	 * @return The request. It is empty if there was none after a while.
	 */
	WebRequest WaitFor(const std::function<bool(const WebRequest&)>& isWanted);

	/**
	 * @brief Lets the time of the server go on until there is a request with a path.
	 * @param method The method, for example "POST".
	 * @param path The start of the path.
	 * @return The request. It is empty if there was none after a while.
	 */
	WebRequest WaitFor(const std::string& method, const std::string& path);

	/**
	 * @brief Sends a text to the web socket that was opened last.
	 * @param text The text.
	 */
	void Send(const std::string& text);

	/**
	 * @brief Closes the web socket that was opened last.
	 * @param code The reason, or 0 to cut the connection without a word.
	 */
	void Close(ushort code);

	/**
	 * @brief Counts the web sockets that are open.
	 * @return The number.
	 */
	size_t CountWebSockets();
};
