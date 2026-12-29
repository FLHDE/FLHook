#include "WebSocket.hpp"
#include "Internet.hpp"

#include <condition_variable>
#include <deque>
#include <mutex>

namespace Plugins::Discord
{
	/**
	 * @brief What the threads of a connection share. One of them reads and one of them writes, because each has to wait at times, and because Wine can't do two
	 * of the same at once.
	 */
	struct WebSocket::Connection
	{
		Request request; // is needed as long as the socket exists
		Handle socket;

		std::mutex mutex; // for everything below
		std::condition_variable hasChanged;
		bool isOpen = false;
		bool isClosed = false;
		uint closeCode = 0;
		std::deque<std::string> toSend;
		std::vector<std::string> received;
		std::optional<ushort> closeWith; // as soon as everything has been sent

		/**
		 * @brief Connects, and reads until the connection has ended.
		 * @param address The address.
		 */
		void Read(const std::string& address);

		/** @brief Sends what there is, until the connection has ended. */
		void Write();
	};

	/**
	 * @brief Connects to the web server.
	 * @param address The address.
	 * @param request Receives the request. It is needed as long as the socket exists.
	 * @return The socket, or an empty one if this did not work.
	 */
	static Handle Connect(const std::string& address, Request& request)
	{
		request = OpenRequest("GET", address);
		if (!request.request || !WinHttpSetOption(request.request.get(), WINHTTP_OPTION_UPGRADE_TO_WEB_SOCKET, nullptr, 0) ||
		    !WinHttpSendRequest(request.request.get(), WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) ||
		    !WinHttpReceiveResponse(request.request.get(), nullptr))
			return nullptr;

		// It is normal that Discord has nothing to say for a while, but it answers a heartbeat every 41 seconds
		DWORD patience = 120'000;
		WinHttpSetOption(request.request.get(), WINHTTP_OPTION_RECEIVE_TIMEOUT, &patience, sizeof(patience));
		return Handle(WinHttpWebSocketCompleteUpgrade(request.request.get(), 0));
	}

	/**
	 * @brief Reads one text. Long ones arrive in several parts.
	 * @param socket The socket.
	 * @return The text, or nothing if the connection has ended.
	 */
	static std::optional<std::string> ReadText(HINTERNET socket)
	{
		constexpr size_t LIMIT = 16 * 1024 * 1024; // so that nobody can fill the memory
		std::string text;
		std::array<char, 8192> part {};
		while (text.size() < LIMIT)
		{
			DWORD size = 0;
			auto type = WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE;
			if (WinHttpWebSocketReceive(socket, part.data(), static_cast<DWORD>(part.size()), &size, &type) != NO_ERROR ||
			    type == WINHTTP_WEB_SOCKET_CLOSE_BUFFER_TYPE)
				return std::nullopt;

			text.append(part.data(), size);
			if (type == WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE || type == WINHTTP_WEB_SOCKET_BINARY_MESSAGE_BUFFER_TYPE)
				return text;
		}
		return std::nullopt;
	}

	/**
	 * @brief Finds out why the web server has closed the connection.
	 * @param socket The socket.
	 * @return The number that it has sent, or 0.
	 */
	static uint ReadCloseCode(HINTERNET socket)
	{
		USHORT code = 0;
		std::array<char, WINHTTP_WEB_SOCKET_MAX_CLOSE_REASON_LENGTH> reason {};
		DWORD size = 0;
		return WinHttpWebSocketQueryCloseStatus(socket, &code, reason.data(), static_cast<DWORD>(reason.size()), &size) == NO_ERROR ? code : 0;
	}

	/** @brief Connects, and reads until the connection has ended. */
	void WebSocket::Connection::Read(const std::string& address)
	{
		socket = Connect(address, request);
		if (socket)
		{
			{
				const std::scoped_lock lock(mutex);
				isOpen = true;
			}
			hasChanged.notify_all();
			while (auto text = ReadText(socket.get()))
			{
				const std::scoped_lock lock(mutex);
				received.push_back(std::move(*text));
			}
		}

		{
			const std::scoped_lock lock(mutex);
			closeCode = socket ? ReadCloseCode(socket.get()) : 0;
			isClosed = true;
		}
		hasChanged.notify_all();
	}

	/** @brief Sends what there is, until the connection has ended. */
	void WebSocket::Connection::Write()
	{
		while (true)
		{
			std::optional<std::string> text;
			ushort code = 0;
			{
				std::unique_lock lock(mutex);
				hasChanged.wait(lock, [this] { return isClosed || isOpen && (!toSend.empty() || closeWith); });
				if (isClosed)
					return;

				if (toSend.empty())
				{
					code = *closeWith;
				}
				else
				{
					text = std::move(toSend.front());
					toSend.pop_front();
				}
			}

			// The rest needs no lock, because the thread of the server must not wait for the network
			if (!text)
			{
				WinHttpWebSocketShutdown(socket.get(), code, nullptr, 0); // the web server answers, which ends the other thread
				return;
			}

			// If this does not work, the other thread notices it too
			WinHttpWebSocketSend(socket.get(), WINHTTP_WEB_SOCKET_UTF8_MESSAGE_BUFFER_TYPE, text->data(), static_cast<DWORD>(text->size()));
		}
	}

	/** @brief Starts to connect. */
	WebSocket::WebSocket(const std::string& address) : connection_(std::make_shared<Connection>())
	{
		RunInBackground([connection = connection_, address] { connection->Read(address); });
		RunInBackground([connection = connection_] { connection->Write(); });
	}

	/** @brief Closes the connection. */
	WebSocket::~WebSocket()
	{
		Close();
	}

	/** @brief Sends a text. */
	void WebSocket::Send(const std::string& text)
	{
		{
			const std::scoped_lock lock(connection_->mutex);
			connection_->toSend.push_back(text);
		}
		connection_->hasChanged.notify_all();
	}

	/** @brief Gets the texts that have arrived since the last time. */
	std::vector<std::string> WebSocket::Receive()
	{
		const std::scoped_lock lock(connection_->mutex);
		return std::exchange(connection_->received, {});
	}

	/** @brief Finds out whether the connection has ended. */
	bool WebSocket::IsClosed() const
	{
		const std::scoped_lock lock(connection_->mutex);
		return connection_->isClosed;
	}

	/** @brief Finds out why the web server has closed the connection. */
	uint WebSocket::GetCloseCode() const
	{
		const std::scoped_lock lock(connection_->mutex);
		return connection_->closeCode;
	}

	/** @brief Closes the connection after everything has been sent. */
	void WebSocket::Close(ushort code)
	{
		{
			const std::scoped_lock lock(connection_->mutex);
			if (!connection_->closeWith)
				connection_->closeWith = code;
		}
		connection_->hasChanged.notify_all();
	}
} // namespace Plugins::Discord
