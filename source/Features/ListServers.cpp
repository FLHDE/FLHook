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

	/** @brief An answer from a list server. Only what is needed here has a name. */
	struct Answer
	{
		static constexpr uint HOST_DATA = 0x7200; // the answer to the entry of the server, <HostDataRes Cx="0x0" HR="0x0" />

		const void* functions;
		uint unknown1;
		uint type;
		uint unknown2[5];
		HRESULT result;
	};
	static_assert(offsetof(Answer, type) == 0x8);
	static_assert(offsetof(Answer, result) == 0x20);

	/** @brief What gundll.dll gives to the reader of a connection. */
	struct Message
	{
		static constexpr uint ANSWER = 1;

		uint unknown1;
		uint type;
		uint unknown2[2];
		const Answer* answer; // if the type is ANSWER
	};
	static_assert(offsetof(Message, answer) == 0x10);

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

	/** @brief What an admin should know about a list server. */
	enum class State
	{
		Unknown,
		Listed,
		Refused,
		NoConnection,
		NoAnswer,
	};

	/** @brief A list server. */
	struct ListServer
	{
		std::string host;
		std::optional<Connection> connection; // FLServer has the one to its own list server
		State reported = State::Unknown;
		mstime connectedAt = 0; // 0 if it isn't connected
		bool hasAnswered = false;
		bool hasRefused = false;

		/**
		 * @brief Creates a list server without a connection.
		 * @param host The address.
		 */
		explicit ListServer(std::string host) : host(std::move(host)) {}
	};

	static std::optional<ListServer> ownListServer; // the one that FLServer knows itself
	static std::list<ListServer> listServers;
	static PatchList patches;
	static HMODULE gunDll = nullptr;
	static bool canReadAnswers = false;

	/**
	 * @brief Finds what FLServer knows about itself.
	 * @return This.
	 */
	static FLServerDocument& GetServerDocument()
	{
		return **reinterpret_cast<FLServerDocument**>(FLSERVER_ADDR(0x278B8));
	}

	/**
	 * @brief Writes to the console and the log whether the server is in a list, if that has changed.
	 * @param listServer The list server.
	 * @param state What has happened.
	 * @param error Why the list server has refused the server.
	 */
	static void Report(ListServer& listServer, State state, HRESULT error = S_OK)
	{
		if (listServer.reported == state)
			return;

		listServer.reported = state;
		const auto& host = listServer.host;
		switch (state)
		{
			case State::Listed:
				AddLog(LogType::Normal, LogLevel::Info, std::format("The server is in the list of {} now.", host));
				break;
			case State::Refused:
				AddLog(LogType::Normal,
				    LogLevel::Warn,
				    std::format("The list server {} has refused the server (error 0x{:08X}), so players don't see it in this list. This happens for example if "
				                "another server has a copy of the same accounts.cfg.",
				        host,
				        static_cast<uint>(error)));
				break;
			case State::NoConnection:
				AddLog(LogType::Normal, LogLevel::Warn, std::format("The list server {} doesn't answer. FLHook keeps trying.", host));
				break;
			case State::NoAnswer:
				AddLog(LogType::Normal, LogLevel::Warn, std::format("The list server {} doesn't say whether the server is in its list.", host));
				break;
			default:
				break;
		}
	}

	/**
	 * @brief Called by gundll.dll for each message from a list server. This replaces CGunWrapper::Read, which does nothing.
	 * @param reader The connection.
	 * @param message The message.
	 * @return Always 0, like the function of the game.
	 */
	static HRESULT __stdcall Read(CGunWrapper* reader, const Message* message)
	{
		TRY_HOOK
		{
			if (message->type != Message::ANSWER || message->answer->type != Answer::HOST_DATA)
				return S_OK;

			auto* listServer = &*ownListServer;
			if (reader != GetServerDocument().listServer)
			{
				const auto other =
				    std::ranges::find_if(listServers, [reader](const ListServer& entry) { return entry.connection && &entry.connection->wrapper == reader; });
				if (other == listServers.end())
					return S_OK;
				listServer = &*other;
			}

			// There can be several answers for one connection. If one of them is an error, the others don't help
			listServer->hasAnswered = true;
			if (FAILED(message->answer->result))
			{
				listServer->hasRefused = true;
				Report(*listServer, State::Refused, message->answer->result);
			}
			else if (!listServer->hasRefused)
				Report(*listServer, State::Listed);
		}
		CATCH_HOOK({})
		return S_OK;
	}

	/**
	 * @brief Lets gundll.dll give us the answers to the entry of the server. It deletes them otherwise, before CGunWrapper::Read is called. This can only be
	 * done when it is loaded, which happens with the first connection.
	 */
	static void LetAnswersThrough()
	{
		if (gunDll || !GetModuleHandleExA(0, "gundll.dll", &gunDll)) // this also keeps it loaded, so that the change can be undone
			return;

		// sub eax, 0x5FFD; je: this is the jump for 0x7200
		constexpr std::array<byte, 7> KNOWN = {0x2D, 0xFD, 0x5F, 0x00, 0x00, 0x74, 0x4D};
		byte* code = reinterpret_cast<byte*>(gunDll) + 0x73EA;
		std::array<byte, KNOWN.size()> current {};
		ReadProcMem(code, current.data(), static_cast<int>(current.size()));
		canReadAnswers = current == KNOWN;
		if (canReadAnswers)
			patches.Write(code + 5, {0x90, 0x90});
		else
			AddLog(LogType::Normal,
			    LogLevel::Warn,
			    "FLHook doesn't know this version of gundll.dll, so it can't tell you whether the server is in the server lists.");
	}

	/**
	 * @brief Remembers when a list server was connected, and tells the admin if it doesn't answer after that.
	 * @param listServer The list server.
	 * @param status The status of the connection.
	 */
	static void WaitForAnswer(ListServer& listServer, Status status)
	{
		constexpr mstime PATIENCE = 60ull * 1000;
		if (status != Status::Connected)
		{
			listServer.connectedAt = 0;
			listServer.hasAnswered = false;
			listServer.hasRefused = false;
		}
		else if (!listServer.connectedAt)
			listServer.connectedAt = Hk::Time::GetUnixMiliseconds();
		else if (canReadAnswers && !listServer.hasAnswered && Hk::Time::GetUnixMiliseconds() - listServer.connectedAt > PATIENCE)
			Report(listServer, State::NoAnswer);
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
		{
			WaitForAnswer(listServer, Status::None); // forgets what was with the last connection
			listServer.connection.emplace(server, listServer.host);
		}
		auto& connection = *listServer.connection;

		connection.wrapper.Update(); // also tries again 10 seconds after it has failed
		if (IGunConnection* gun = connection.wrapper.GetConnection())
			(*reinterpret_cast<ConnectionFunctions**>(gun))->readMessages(gun, &connection.wrapper);

		const auto status = static_cast<Status>(connection.wrapper.GetStatus());
		WaitForAnswer(listServer, status);
		if (status == connection.status)
		{
			// Like FLServer, register again after 13 hours
			if (status == Status::Connected && Hk::Time::GetUnixMiliseconds() - listServer.connectedAt > 13ull * 60 * 60 * 1000)
				listServer.connection.reset();
			return;
		}

		connection.status = status;
		switch (status)
		{
			case Status::Connected:
				if (!SendEntry(server, connection)) // Read gets the answer
					Report(listServer, State::NoConnection);
				break;
			case Status::Disconnected:
				listServer.connection.reset();
				break;
			case Status::Failed:
				Report(listServer, State::NoConnection);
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
			if (!ownListServer)
				return;

			auto& server = GetServerDocument();
			LetAnswersThrough();
			ownListServer->host = server.host ? server.host : "";
			WaitForAnswer(*ownListServer, static_cast<Status>(own->GetStatus()));

			for (auto& listServer : listServers)
			{
				if (!server.host || !IsSameText(listServer.host, server.host))
					Update(server, listServer);
			}
		}
		CATCH_HOOK({})
	}

	/** @brief Reads the settings, and starts to register the server. */
	void Start()
	{
		ownListServer.emplace("");
		for (const auto& host : FLHookConfig::GetConst()->general.moreListServers)
			listServers.emplace_back(host);

		patches.Jump(GetProcAddress(GetModuleHandleA("dalib.dll"), "?Read@CGunWrapper@@UAGJPAUGUNQueueMessage@Gun2@@@Z"), Read);
		patches.ReplacePointer(FLSERVER_ADDR(0x1B0D0), UpdateAll);
	}

	/** @brief Disconnects from the list servers. */
	void Stop()
	{
		// FLServer holds this while it uses its own connection, so UpdateAll can't be running after that
		const HANDLE lock = *reinterpret_cast<HANDLE*>(FLSERVER_ADDR(0x27868));
		const bool isLocked = lock && WaitForSingleObject(lock, 5000) != WAIT_TIMEOUT;
		patches.Undo();
		listServers.clear();
		ownListServer.reset();
		canReadAnswers = false;
		if (gunDll)
			FreeLibrary(std::exchange(gunDll, nullptr));
		if (isLocked)
			ReleaseMutex(lock);
	}
} // namespace ListServers
