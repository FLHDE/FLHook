#include "Global.hpp"
#include "Admin/AdminSocket.hpp"

#include <WS2tcpip.h>

/** @brief Sends an answer as it is. */
void CSocket::DoPrint(const std::string& text)
{
	std::wstring wideText = ToWide(text);
	if (!wideText.ends_with(L'\n'))
		wideText += L'\n';
	wideText = ReplaceStr(wideText, L"\n", L"\r\n");

	const int bufferSize = 300000;
	setsockopt(this->socket, SOL_SOCKET, SO_SNDBUF, reinterpret_cast<const char*>(&bufferSize), sizeof(bufferSize));

	std::string data = isUnicode ? std::string(reinterpret_cast<const char*>(wideText.data()), wideText.size() * sizeof(wchar_t)) : ToNarrow(wideText);
	if (isEncrypted)
	{
		// Only blocks of 8 bytes can be encrypted, so the last one is filled up with zeros.
		data.resize((data.size() + 7) / 8 * 8);
		SwapBytes(data.data(), data.size());
		Blowfish_Encrypt(blowfish.get(), data.data(), data.size());
		SwapBytes(data.data(), data.size());
	}

	send(this->socket, data.data(), static_cast<int>(data.size()), 0);
}

/** @brief Who this is, for the log. */
std::wstring CSocket::GetAdminName()
{
	return std::format(L"Socket connection ({}:{})", ToWide(ip), port);
}

namespace AdminSocket
{
	/** @brief A port for one kind of text. */
	struct Listener
	{
		const char* name {};
		int FLHookConfig::Socket::* port {};
		bool unicode = false;
		bool encrypted = false;
		SOCKET socket = INVALID_SOCKET;
	};

	/** @brief A program that is connected. */
	struct Connection
	{
		CSocket socket;
		std::wstring pending; // the start of a command, of which the rest has not arrived yet
	};

	// There are up to four ports, for ASCII and for Unicode text, each of them with and without encryption.
	static std::array<Listener, 4> listeners = {{
	    {"ascii", &FLHookConfig::Socket::port, false, false},
	    {"unicode", &FLHookConfig::Socket::wPort, true, false},
	    {"encrypted-ascii", &FLHookConfig::Socket::ePort, false, true},
	    {"encrypted-unicode", &FLHookConfig::Socket::eWPort, true, true},
	}};
	static std::list<Connection> connections;

	/** @brief Opens the ports that are in the settings. */
	void Open()
	{
		WSADATA winsockData;
		WSAStartup(MAKEWORD(2, 0), &winsockData);

		const auto& config = FLHookConfig::GetConst()->socket;
		for (const auto& [password, rights] : FLHookConfig::Socket {}.passRightsMap)
		{
			if (!config.passRightsMap.contains(password))
				continue;

			Console::ConErr(
			    std::format("socket: change the password {} in the settings first, because everybody knows it. No port is open", ToNarrow(password)));
			return;
		}

		sockaddr_in address {};
		address.sin_family = AF_INET;
		if (InetPtonA(AF_INET, config.bindAddress.c_str(), &address.sin_addr) != 1)
		{
			Console::ConErr(std::format("socket: \"{}\" is not an address like 127.0.0.1, so no port is open", config.bindAddress));
			return;
		}

		for (auto& listener : listeners)
		{
			const int port = config.*listener.port;
			if (port <= 0 || (listener.encrypted && !config.blowfish))
				continue;

			listener.socket = socket(AF_INET, SOCK_STREAM, 0);
			address.sin_port = htons(static_cast<u_short>(port));
			if (::bind(listener.socket, reinterpret_cast<sockaddr*>(&address), sizeof(address)) == 0 && listen(listener.socket, SOMAXCONN) == 0)
			{
				Console::ConInfo(std::format("socket({}): listening on {}:{}", listener.name, config.bindAddress, port));
				continue;
			}

			Console::ConErr(std::format("socket({}): can't listen on {}:{}, is this port already in use?", listener.name, config.bindAddress, port));
			closesocket(listener.socket);
			listener.socket = INVALID_SOCKET;
		}
	}

	/** @brief Closes the ports and all connections. */
	void Close()
	{
		for (auto& listener : listeners)
		{
			if (listener.socket != INVALID_SOCKET)
				closesocket(listener.socket);
			listener.socket = INVALID_SOCKET;
		}

		for (const auto& connection : connections)
			closesocket(connection.socket.socket);
		connections.clear();
	}

	/**
	 * @brief Checks whether there is a new connection, or something to read. Does not wait for it.
	 * @param socket The socket.
	 * @return True if that is the case.
	 */
	static bool IsReady(SOCKET socket)
	{
		FD_SET sockets;
		FD_ZERO(&sockets);
		FD_SET(socket, &sockets);
		const timeval noTime = {0, 0};
		return select(0, &sockets, nullptr, nullptr, &noTime) != 0;
	}

	/** @brief Accepts everyone who wants to connect. */
	static void AcceptConnections()
	{
		for (const auto& listener : listeners)
		{
			if (listener.socket == INVALID_SOCKET || !IsReady(listener.socket))
				continue;

			sockaddr_in address {};
			int length = sizeof(address);
			auto& socket = connections.emplace_back().socket;
			socket.socket = accept(listener.socket, reinterpret_cast<sockaddr*>(&address), &length);
			ulong nonBlocking = 1;
			ioctlsocket(socket.socket, FIONBIO, &nonBlocking);
			socket.ip = inet_ntoa(address.sin_addr);
			socket.port = ntohs(address.sin_port);
			socket.isUnicode = listener.unicode;
			socket.isEncrypted = listener.encrypted;
			socket.blowfish = FLHookConfig::GetConst()->socket.blowfish;
			Console::ConInfo(std::format("socket({}): new socket connection from {}:{}", listener.name, socket.ip, socket.port));
			socket.Print("Welcome to FLHack, please authenticate");
		}
	}

	/**
	 * @brief Runs a command, or checks the password if there was none yet.
	 * @param socket The connection.
	 * @param text The line that has arrived.
	 * @return False if the connection is to be closed.
	 */
	static bool ProcessCommand(CSocket& socket, const std::wstring& text)
	{
		if (ToLower(text).starts_with(L"quit"))
		{
			socket.DoPrint("Goodbye.\r");
			Console::ConInfo("socket: connection closed");
			return false;
		}

		if (!socket.isAuthed)
		{
			const auto passwordPosition = ToLower(text).find(L"pass ");
			if (passwordPosition == std::wstring::npos)
			{
				socket.Print("ERR Please authenticate first");
				return true;
			}

			const auto& passwords = FLHookConfig::GetConst()->socket.passRightsMap;
			const auto rights = passwords.find(Trim(text.substr(passwordPosition + 5)));
			if (text.length() >= 256 || rights == passwords.end())
			{
				socket.DoPrint("ERR Wrong password");
				socket.DoPrint("Goodbye.\r");
				Console::ConInfo("socket: connection closed (invalid pass)");
				AddLog(LogType::Normal, LogLevel::Info, std::format("socket: socket connection from {}:{} closed (invalid pass)", socket.ip, socket.port));
				return false;
			}

			socket.isAuthed = true;
			socket.SetRightsByString(rights->second);
			socket.Print("OK");
			Console::ConInfo("socket: socket authentication successful");
			return true;
		}

		if (const auto command = Trim(text); command != L"eventmode")
			socket.ExecuteCommandString(command);
		else if (socket.rights & RIGHT_EVENTMODE)
		{
			socket.Print("OK");
			socket.isEventMode = true;
		}
		else
			socket.Print("ERR No permission");

		return true;
	}

	/**
	 * @brief Reads what has arrived, and runs the commands in it.
	 * @param connection The connection.
	 * @return False if the connection is to be closed.
	 */
	static bool ReadCommands(Connection& connection)
	{
		auto& [socket, pending] = connection;
		if (!IsReady(socket.socket))
			return true;

		ulong size = 0;
		ioctlsocket(socket.socket, FIONREAD, &size);
		std::string data(size, '\0');
		if (const int received = recv(socket.socket, data.data(), size, 0); received <= 0)
		{
			if (FLHookConfig::GetConst()->general.debugMode)
				Console::ConWarn(std::format("Socket Error - recv: {} - WSAGetLastError: {}", received, WSAGetLastError()));
			Console::ConWarn("socket: socket connection closed");
			return false;
		}

		if (socket.isEncrypted)
		{
			SwapBytes(data.data(), size);
			Blowfish_Decrypt(socket.blowfish.get(), data.data(), size);
			SwapBytes(data.data(), size);
		}

		// Encrypted text is filled up with zeros.
		if (socket.isUnicode)
		{
			pending.append(reinterpret_cast<const wchar_t*>(data.data()), size / 2);
			std::erase(pending, L'\0');
		}
		else
		{
			std::erase(data, '\0');
			pending += ToWide(data);
		}

		// Those who are not logged in have no reason to send much.
		if (const size_t limit = socket.isAuthed ? 500 * 1024 : 1024; pending.length() > limit)
		{
			Console::ConWarn("socket: socket connection closed (possible ddos attempt)");
			AddLog(LogType::Normal, LogLevel::Info, std::format("socket: socket connection from {}:{} closed (possible ddos attempt)", socket.ip, socket.port));
			return false;
		}

		// Commands end with \n or \r\n.
		for (size_t end = 0; (end = pending.find(L'\n')) != std::wstring::npos;)
		{
			std::wstring command = pending.substr(0, end);
			pending.erase(0, end + 1);
			if (command.ends_with(L'\r'))
				command.pop_back();

			if (!ProcessCommand(socket, command))
				return false;
		}

		return true;
	}

	/** @brief Accepts new connections, and runs the commands that have arrived. */
	void ProcessCommands()
	{
		AcceptConnections();

		for (auto connection = connections.begin(); connection != connections.end();)
		{
			if (ReadCommands(*connection))
			{
				++connection;
				continue;
			}

			closesocket(connection->socket.socket);
			connection = connections.erase(connection);
		}
	}
} // namespace AdminSocket

/** @brief Sends an event to the programs that are connected to the admin socket, and to the plugins. */
void ProcessEvent(const std::wstring& text)
{
	CallPluginsBefore(HookedCall::FLHook__ProcessEvent, text);

	for (auto& [socket, pending] : AdminSocket::connections)
	{
		if (socket.isEventMode)
			socket.Print(ToNarrow(text));
	}
}
