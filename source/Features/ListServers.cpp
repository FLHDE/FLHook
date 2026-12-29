#include "Global.hpp"

#include <FLHook/Hooks/PatchList.hpp>
#include "Features/ListServers.hpp"

namespace ListServers
{
	/** @brief What CGunWrapper::GetStatus returns. */
	enum class Status
	{
		None,
		Connecting,
		Connected,
		Disconnected,
		Failed,
	};

	/** @brief What FLServer knows about itself. Only what is needed here has a name. */
	struct FLServerDocument
	{
		char unknown1[0xC8];
		CGunWrapper* listServer;
		char unknown2[0x808 - 0xCC];
		const char* host; // null if there is none
		char unknown3[0x814 - 0x80C];
		uint port;
		char unknown4[0x850 - 0x818];
		GUID game;
	};
	static_assert(offsetof(FLServerDocument, listServer) == 0xC8);
	static_assert(offsetof(FLServerDocument, host) == 0x808);
	static_assert(offsetof(FLServerDocument, port) == 0x814);
	static_assert(offsetof(FLServerDocument, game) == 0x850);

	/** @brief The functions of a connection to a list server. Only the one that FLServer calls itself has a name. */
	struct ConnectionFunctions
	{
		FARPROC others[8];
		long(__stdcall* readMessages)(IGunConnection* connection, CGunWrapper* reader);
	};

	/**
	 * @brief Finds the version of the game, which list servers want to know.
	 * @return The version as a text, in the type that the game uses for that.
	 */
	static ushort* GetGameVersion()
	{
		static std::wstring version;
		version = std::to_wstring(*reinterpret_cast<int*>(FLSERVER_ADDR(0x278C0)));
		return reinterpret_cast<ushort*>(version.data());
	}

	/** @brief A connection to a list server. When it has ended, it can't be used again. */
	struct Connection
	{
		CGunWrapper wrapper;
		Status status = Status::None;
		ULONGLONG connectedAt = 0;

		/**
		 * @brief Starts to connect.
		 * @param server What FLServer knows about itself.
		 * @param host The address of the list server.
		 */
		Connection(FLServerDocument& server, const std::string& host) : wrapper("..\\exe\\gundll.dll", server.game, host.c_str(), server.port, GetGameVersion())
		{
		}
		Connection(const Connection&) = delete;
		Connection& operator=(const Connection&) = delete;
	};

	/** @brief A list server from the settings. */
	struct ListServer
	{
		std::string host;
		std::optional<Connection> connection;
		std::optional<bool> isListed; // what the console has said last

		/**
		 * @brief Creates a list server without a connection.
		 * @param host The address.
		 */
		explicit ListServer(std::string host) : host(std::move(host)) {}
	};

	static std::list<ListServer> listServers;
	static PatchList patches;

	/**
	 * @brief Writes to the console and the log whether the server is in a list, if that has changed.
	 * @param listServer The list server.
	 * @param isListed Whether it is.
	 */
	static void Report(ListServer& listServer, bool isListed)
	{
		if (listServer.isListed == isListed)
			return;

		listServer.isListed = isListed;
		if (isListed)
			AddLog(LogType::Normal, LogLevel::Info, std::format("The server is in the list of {} now.", listServer.host));
		else
			AddLog(LogType::Normal, LogLevel::Warn, std::format("The list server {} doesn't answer. FLHook keeps trying.", listServer.host));
	}

	/**
	 * @brief Sends the name and the description of the server to a list server. FLServer has a function for that, which uses its own connection, so it gets
	 * this one for a moment.
	 * @param server What FLServer knows about itself.
	 * @param connection The connection.
	 * @return Whether that has worked.
	 */
	static bool SendEntry(FLServerDocument& server, Connection& connection)
	{
		const auto send = reinterpret_cast<bool(__thiscall*)(FLServerDocument*)>(FLSERVER_ADDR(0xC6F0));
		CGunWrapper* own = std::exchange(server.listServer, &connection.wrapper);
		const bool isSent = send(&server);
		server.listServer = own;
		return isSent;
	}

	/**
	 * @brief Connects to a list server, or keeps the connection alive. This does the same as FLServer for its own list server.
	 * @param server What FLServer knows about itself.
	 * @param listServer The list server.
	 */
	static void Update(FLServerDocument& server, ListServer& listServer)
	{
		if (!listServer.connection)
			listServer.connection.emplace(server, listServer.host);
		auto& connection = *listServer.connection;

		connection.wrapper.Update(); // also tries again 10 seconds after it has failed
		if (IGunConnection* gun = connection.wrapper.GetConnection())
			(*reinterpret_cast<ConnectionFunctions**>(gun))->readMessages(gun, &connection.wrapper);

		const auto status = static_cast<Status>(connection.wrapper.GetStatus());
		if (status == connection.status)
		{
			// Like FLServer, register again after 13 hours
			if (status == Status::Connected && GetTickCount64() - connection.connectedAt > 13ull * 60 * 60 * 1000)
				listServer.connection.reset();
			return;
		}

		connection.status = status;
		switch (status)
		{
			case Status::Connected:
				connection.connectedAt = GetTickCount64();
				Report(listServer, SendEntry(server, connection));
				break;
			case Status::Disconnected:
				listServer.connection.reset();
				break;
			case Status::Failed:
				Report(listServer, false);
				break;
			default:
				break;
		}
	}

	/**
	 * @brief Hook: called every second instead of CGunWrapper::Update, as long as players may join over the internet.
	 * @param own The connection of FLServer to its own list server.
	 */
	static void __fastcall UpdateAll(CGunWrapper* own)
	{
		own->Update();

		TRY_HOOK
		{
			auto& server = **reinterpret_cast<FLServerDocument**>(FLSERVER_ADDR(0x278B8));
			for (auto& listServer : listServers)
			{
				if (!server.host || _stricmp(listServer.host.c_str(), server.host) != 0)
					Update(server, listServer);
			}
		}
		CATCH_HOOK({})
	}

	/** @brief Reads the settings, and starts to register the server. */
	void Start()
	{
		for (const auto& host : FLHookConfig::GetConst()->general.moreListServers)
			listServers.emplace_back(host);

		if (!listServers.empty())
			patches.ReplacePointer(FLSERVER_ADDR(0x1B0D0), UpdateAll);
	}

	/** @brief Disconnects from the list servers. */
	void Stop()
	{
		if (listServers.empty())
			return;

		// FLServer holds this while it uses its own connection, so UpdateAll can't be running after that
		const HANDLE lock = *reinterpret_cast<HANDLE*>(FLSERVER_ADDR(0x27868));
		const bool isLocked = lock && WaitForSingleObject(lock, 5000) != WAIT_TIMEOUT;
		patches.Undo();
		listServers.clear();
		if (isLocked)
			ReleaseMutex(lock);
	}
} // namespace ListServers
