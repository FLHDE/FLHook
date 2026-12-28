#include "FakeWebServer.hpp"

#include <WS2tcpip.h>
#include <bcrypt.h>
#include <wincrypt.h>

#pragma comment(lib, "bcrypt.lib")
#pragma comment(lib, "crypt32.lib")

constexpr byte TEXT_FRAME = 0x81;
constexpr byte CLOSE_FRAME = 0x88;

/**
 * @brief Reads a part of a message.
 * @param connection The connection.
 * @param size The number of bytes.
 * @return The bytes, or nothing if the connection has ended.
 */
static std::optional<std::string> ReadBytes(SOCKET connection, size_t size)
{
	std::string bytes(size, '\0');
	size_t done = 0;
	while (done < size)
	{
		const int count = recv(connection, bytes.data() + done, static_cast<int>(size - done), 0);
		if (count <= 0)
			return std::nullopt;
		done += count;
	}
	return bytes;
}

/**
 * @brief Reads the start of a request, up to the empty line.
 * @param connection The connection.
 * @return The lines, or nothing if the connection has ended.
 */
static std::optional<std::string> ReadHeaders(SOCKET connection)
{
	std::string headers;
	while (!headers.ends_with("\r\n\r\n"))
	{
		const auto next = ReadBytes(connection, 1);
		if (!next)
			return std::nullopt;
		headers += *next;
	}
	return headers;
}

/**
 * @brief Finds a line of a request.
 * @param headers The lines.
 * @param name The name of the line.
 * @return What it says, or an empty text.
 */
static std::string GetHeader(const std::string& headers, const std::string& name)
{
	const auto start = headers.find("\r\n" + name + ": ");
	if (start == std::string::npos)
		return "";
	const auto value = start + name.size() + 4;
	return headers.substr(value, headers.find("\r\n", value) - value);
}

/**
 * @brief Calculates what a web server has to answer to a web socket, so that the other side knows that it understands these.
 * @param key What the other side has sent.
 * @return The answer.
 */
static std::string CreateAcceptKey(const std::string& key)
{
	std::string text = key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11"; // the same for everybody
	std::array<byte, 20> hash {};
	BCryptHash(BCRYPT_SHA1_ALG_HANDLE, nullptr, 0, reinterpret_cast<byte*>(text.data()), text.size(), hash.data(), hash.size());

	std::array<char, 64> base64 {};
	DWORD size = base64.size();
	CryptBinaryToStringA(hash.data(), hash.size(), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, base64.data(), &size);
	return {base64.data(), size};
}

/**
 * @brief Sends a message to a web socket.
 * @param connection The connection.
 * @param kind The first byte.
 * @param text The text.
 */
static void SendFrame(SOCKET connection, byte kind, const std::string& text)
{
	std::string frame(1, static_cast<char>(kind));
	if (text.size() < 126)
		frame += static_cast<char>(text.size());
	else
	{
		REQUIRE(text.size() < 0x10000);
		frame += static_cast<char>(126);
		frame += static_cast<char>(text.size() >> 8);
		frame += static_cast<char>(text.size() & 0xFF);
	}
	frame += text;
	send(connection, frame.data(), static_cast<int>(frame.size()), 0);
}

FakeWebServer::FakeWebServer()
{
	sockaddr_in place {AF_INET};
	inet_pton(AF_INET, "127.0.0.1", &place.sin_addr);
	int size = sizeof(place);
	REQUIRE(bind(listener_, reinterpret_cast<sockaddr*>(&place), size) == 0);
	REQUIRE(listen(listener_, 5) == 0);
	getsockname(listener_, reinterpret_cast<sockaddr*>(&place), &size);
	port_ = std::to_string(ntohs(place.sin_port));

	threads_.emplace_back([this] {
		for (SOCKET connection = 0; (connection = accept(listener_, nullptr, nullptr)) != INVALID_SOCKET;)
		{
			const std::scoped_lock lock(mutex_);
			connections_.insert(connection);
			threads_.emplace_back(&FakeWebServer::Serve, this, connection);
		}
	});
}

FakeWebServer::~FakeWebServer()
{
	closesocket(listener_);
	threads_.front().join(); // no new ones after that
	{
		const std::scoped_lock lock(mutex_);
		for (const SOCKET connection : connections_)
			shutdown(connection, SD_BOTH);
	}
	for (auto& thread : threads_ | std::views::drop(1))
		thread.join();
}

/** @brief Talks to somebody who has connected. */
void FakeWebServer::Serve(SOCKET connection)
{
	if (const auto headers = ReadHeaders(connection))
	{
		WebRequest request;
		std::istringstream(*headers) >> request.method >> request.path;
		request.headers = *headers;

		if (const auto key = GetHeader(*headers, "Sec-WebSocket-Key"); !key.empty())
		{
			const auto answer = std::format(
			    "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: {}\r\n\r\n", CreateAcceptKey(key));
			send(connection, answer.data(), static_cast<int>(answer.size()), 0);
			ServeWebSocket(connection, request.path);
		}
		else
		{
			const auto length = GetHeader(*headers, "Content-Length");
			request.text = ReadBytes(connection, length.empty() ? 0 : std::stoul(length)).value_or("");
			const auto answer = "HTTP/1.1 " + FindAnswer(request);
			send(connection, answer.data(), static_cast<int>(answer.size()), 0);
		}
	}

	shutdown(connection, SD_SEND);
	const std::scoped_lock lock(mutex_);
	connections_.erase(connection);
	closesocket(connection);
}

/** @brief Reads what arrives on a web socket until it is closed. */
void FakeWebServer::ServeWebSocket(SOCKET connection, const std::string& path)
{
	{
		const std::scoped_lock lock(mutex_);
		webSockets_.push_back(connection);
		requests_.push_back({"socket", path, "", "open"});
	}

	while (const auto start = ReadBytes(connection, 2))
	{
		size_t size = (*start)[1] & 0x7F;
		if (size == 126)
		{
			const auto longSize = ReadBytes(connection, 2).value_or(std::string(2, '\0'));
			size = static_cast<byte>(longSize[0]) << 8 | static_cast<byte>(longSize[1]);
		}
		const auto mask = ReadBytes(connection, 4).value_or(std::string(4, '\0')); // what a client sends is always changed with this
		auto text = ReadBytes(connection, size).value_or("");
		for (size_t i = 0; i < text.size(); i++)
			text[i] ^= mask[i % 4];

		const auto kind = static_cast<byte>((*start)[0]);
		const std::scoped_lock lock(mutex_);
		if (kind == TEXT_FRAME)
			requests_.push_back({"socket", path, "", text});
		else if (kind == CLOSE_FRAME)
		{
			const uint code = text.size() >= 2 ? static_cast<byte>(text[0]) << 8 | static_cast<byte>(text[1]) : 0;
			requests_.push_back({"socket", path, "", std::format("close {}", code)});
			SendFrame(connection, CLOSE_FRAME, text); // is polite
			break;
		}
	}

	const std::scoped_lock lock(mutex_);
	std::erase(webSockets_, connection);
}

/** @brief Finds the answer to a request. */
std::string FakeWebServer::FindAnswer(const WebRequest& request)
{
	const std::scoped_lock lock(mutex_);
	requests_.push_back(request);
	const auto start = request.method + " " + request.path;
	for (const auto& [asked, answer] : answers_)
	{
		if (start.starts_with(asked))
			return answer;
	}
	return "200 OK\r\n\r\n{}";
}

/** @brief Decides what is answered from now on. */
void FakeWebServer::SetAnswer(const std::string& request, const std::string& answer)
{
	const std::scoped_lock lock(mutex_);
	answers_[request] = answer;
}

/** @brief Finds the first request of a kind that nobody has asked for yet, and forgets all before it. */
std::optional<WebRequest> FakeWebServer::Take(const std::function<bool(const WebRequest&)>& isWanted)
{
	const std::scoped_lock lock(mutex_);
	const auto found = std::ranges::find_if(requests_, isWanted);
	if (found == requests_.end())
		return std::nullopt;

	auto request = *found;
	requests_.erase(requests_.begin(), std::next(found));
	return request;
}

/** @brief Lets the time of the server go on until there is a request of a kind. */
WebRequest FakeWebServer::WaitFor(const std::function<bool(const WebRequest&)>& isWanted)
{
	for (int i = 0; i < 100; i++)
	{
		Wait(1);
		if (auto request = Take(isWanted))
			return *request;
		Sleep(20); // everything happens in the background, which needs real time
	}
	return {};
}

/** @brief Lets the time of the server go on until there is a request with a path. */
WebRequest FakeWebServer::WaitFor(const std::string& method, const std::string& path)
{
	return WaitFor([&](const WebRequest& request) { return request.method == method && request.path.starts_with(path); });
}

/** @brief Sends a text to the web socket that was opened last. */
void FakeWebServer::Send(const std::string& text)
{
	const std::scoped_lock lock(mutex_);
	REQUIRE(!webSockets_.empty());
	SendFrame(webSockets_.back(), TEXT_FRAME, text);
}

/** @brief Closes the web socket that was opened last. */
void FakeWebServer::Close(ushort code)
{
	const std::scoped_lock lock(mutex_);
	REQUIRE(!webSockets_.empty());
	if (code)
		SendFrame(webSockets_.back(), CLOSE_FRAME, {static_cast<char>(code >> 8), static_cast<char>(code & 0xFF)});
	else
		shutdown(webSockets_.back(), SD_BOTH);
}

/** @brief Counts the web sockets that are open. */
size_t FakeWebServer::CountWebSockets()
{
	const std::scoped_lock lock(mutex_);
	return webSockets_.size();
}
