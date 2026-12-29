#include "FakeNetwork.hpp"

#include <FLHook/Hooks/PatchList.hpp>

#include <iostream>

namespace FakeNetwork
{
	static PatchList fakes;
	static std::map<CDPClientProxy*, std::vector<Packet>> packets;
	static std::map<CDPClientProxy*, DPN_CONNECTION_INFO> connections;
	static std::set<CDPClientProxy*> closed; // by the server, which does not know yet that they are gone

	/**
	 * @brief Replaces a function of the game.
	 * @param library The DLL of the function.
	 * @param function The name of the function, as the DLL exports it.
	 * @param fake The function that is called instead.
	 */
	template<typename Function>
	static void Replace(const char* library, const char* function, Function fake)
	{
		auto* address = reinterpret_cast<void*>(GetProcAddress(LoadLibraryA(library), function));
		if (!address)
			throw std::runtime_error(std::format("{} has no function {}", library, function));
		fakes.Jump(address, fake);
	}

	// __fastcall with an unused second argument is how a function outside of a class can take the place of one inside.
	using Unused = void*;

	/** @brief All players have the same address. Only the functions of DirectPlay that FLHook calls do something. */
	class DirectPlay
	{
		/**
		 * @brief Stands in for the function of DirectPlay that finds the address of a client.
		 * @param self The object itself.
		 * @param address Receives the address.
		 * @return That it has worked.
		 */
		static HRESULT __stdcall GetClientAddress(DirectPlay* self, uint, DirectPlay** address, ulong)
		{
			*address = self;
			return S_OK;
		}

		/**
		 * @brief Stands in for the function of DirectPlay that finds a part of an address.
		 * @param value Receives the IP address.
		 * @return That it has worked.
		 */
		static HRESULT __stdcall GetComponentByName(DirectPlay*, const wchar_t*, wchar_t* value, ulong*, ulong*)
		{
			wcscpy_s(value, 16, L"127.0.0.1");
			return S_OK;
		}

		/**
		 * @brief Stands in for the function of DirectPlay that frees an object.
		 * @return That nobody uses it anymore.
		 */
		static ulong __stdcall Release(DirectPlay*) { return 0; }

		std::array<void*, 17> functions_ {nullptr,
		    nullptr,
		    Release,
		    nullptr,
		    nullptr,
		    nullptr,
		    nullptr,
		    nullptr,
		    nullptr,
		    nullptr,
		    GetClientAddress,
		    nullptr,
		    nullptr,
		    nullptr,
		    nullptr,
		    nullptr,
		    GetComponentByName};
		void** table_ = functions_.data();

	  public:
		/**
		 * @brief Finds what the game takes for an object of DirectPlay.
		 * @return The object.
		 */
		void** const* Get() { return &table_; }
	};

	/**
	 * @brief Stands in for the constructor of CDPServer.
	 * @param server The memory for the object.
	 * @return The object.
	 */
	static CDPServer* __fastcall CreateServer(CDPServer* server, Unused)
	{
		static DirectPlay directPlay;
		reinterpret_cast<void**>(server)[1] = const_cast<void***>(directPlay.Get());
		*reinterpret_cast<CDPServer**>(GetProcAddress(GetModuleHandleA("dalib.dll"), "?m_pServer@CDPServer@@1PAV1@A")) = server;
		return server;
	}

	/**
	 * @brief Keeps a packet for TakePackets, and does not send it.
	 * @param connection The player who would get it.
	 * @param data The packet.
	 * @param size The size of the packet.
	 * @return That it has worked.
	 */
	static bool __fastcall Send(CDPClientProxy* connection, Unused, const std::byte* data, ulong size)
	{
		packets[connection].emplace_back(data, data + size);
		return true;
	}

	/**
	 * @brief Forgets the packets of a player who leaves. If the server has kicked them, it is told by TellWhoIsGone.
	 * @param connection The connection of the player.
	 * @return That it has worked.
	 */
	static bool __fastcall Close(CDPClientProxy* connection, Unused)
	{
		packets.erase(connection);
		connections.erase(connection);
		closed.insert(connection);
		return true;
	}

	/**
	 * @brief Stands in for functions with one argument that do not have to do anything.
	 * @return That it has worked.
	 */
	static bool __stdcall Accept(void*)
	{
		return true;
	}

	/**
	 * @brief Stands in for functions with two arguments that do not have to do anything.
	 * @return That it has worked.
	 */
	static bool __stdcall AcceptTwo(void*, ulong)
	{
		return true;
	}

	/** @brief Stands in for functions without a result that do not have to do anything. */
	static void __stdcall Ignore(void*)
	{
	}

	/**
	 * @brief Finds the values for a connection. A new one has a ping of 50 ms.
	 * @param connection The connection of the player.
	 * @return The values.
	 */
	static DPN_CONNECTION_INFO& GetValues(CDPClientProxy* connection)
	{
		return connections.try_emplace(connection, DPN_CONNECTION_INFO {.dwRoundTripLatencyMS = 50}).first->second;
	}

	/** @brief Finds what the server gets to know about the connection of a player. */
	DPN_CONNECTION_INFO& GetConnection(uint client)
	{
		return GetValues(clientProxyArray[client - 1]);
	}

	/**
	 * @brief Tells the server about the connection of a player.
	 * @param connection The connection of the player.
	 * @param statistics Receives the values.
	 * @return That it has worked.
	 */
	static bool __fastcall GetStatistics(CDPClientProxy* connection, Unused, DPN_CONNECTION_INFO* statistics)
	{
		*statistics = GetValues(connection);
		return true;
	}

	/**
	 * @brief Prints an error that the game would show in a window.
	 * @param text The text.
	 * @param title The title of the window.
	 * @return That the game should go on.
	 */
	static int WINAPI PrintMessage(HWND, const char* text, const char* title, UINT)
	{
		std::cerr << title << ": " << text << "\n";
		return IDIGNORE;
	}

	/**
	 * @brief Calls one of the virtual functions that the game calls when DirectPlay has a new connection or has lost one.
	 * @param connection The connection.
	 * @param function The number of the function.
	 * @param argument What the function gets.
	 */
	static void Call(CDPClientProxy* connection, int function, uint argument = 0)
	{
		const auto* functions = *reinterpret_cast<void***>(connection);
		reinterpret_cast<void(__fastcall*)(CDPClientProxy*, Unused, uint)>(functions[function])(connection, nullptr, argument);
	}

	/**
	 * @brief Tells the server that a player has gone, and deletes the connection. The game does both when DirectPlay has lost it.
	 * @param connection The connection.
	 */
	static void End(CDPClientProxy* connection)
	{
		Call(connection, 2);
		packets.erase(connection);
		connections.erase(connection);
		closed.erase(connection);
		Call(connection, 4, 1); // the destructor, which also frees the memory
	}

	/** @brief Stands in for the function that the server calls in each update to get messages. They only say whose connection the server has closed. */
	static void TellWhoIsGone()
	{
		for (auto* connection : std::exchange(closed, {}))
		{
			if (std::ranges::find(clientProxyArray, clientProxyArray + MAX_CLIENT_ID, connection) != clientProxyArray + MAX_CLIENT_ID)
				End(connection);
		}
	}

	/** @brief Replaces the functions of the game that use the network. */
	void Install()
	{
		const auto* game = "dalib.dll";
		Replace(game, "??0CDPServer@@QAE@XZ", CreateServer);
		Replace(game, "?BeginHosting@CDPServer@@QAE_NI@Z", Accept);
		Replace(game, "?SetMaxPlayers@CDPServer@@QAEXH@Z", Ignore);
		Replace(game, "?SetPassword@CDPServer@@QAEXPBG@Z", Ignore);
		Replace(game, "?SetSessionName@CDPServer@@QAEXPBG@Z", Ignore);
		Replace(game, "?SetEnumResponse@CDPServer@@QAE_NPAXK@Z", AcceptTwo);
		Replace(game, "?DispatchMsgs@CDPServer@@QAEXXZ", TellWhoIsGone);
		Replace(game, "?Send@CDPClientProxy@@QAE_NPAXK@Z", Send);
		Replace(game, "?Disconnect@CDPClientProxy@@QAE_NXZ", Close);
		Replace(game, "?GetConnectionStats@CDPClientProxy@@QAE_NPAU_DPN_CONNECTION_INFO@@@Z", GetStatistics);
		Replace(game, "?GetLinkSaturation@CDPClientProxy@@QAENXZ", +[] { return 0.0; });
		Replace(game, "?GetSendQBytes@CDPClientProxy@@QAEIXZ", +[] { return 0u; });
		Replace(game, "?GetSendQSize@CDPClientProxy@@QAEIXZ", +[] { return 0u; });
		Replace("user32.dll", "MessageBoxA", PrintMessage);
	}

	/** @brief Connects somebody to the server. */
	uint Connect()
	{
		auto* connection = directPlayServer->CreateClientProxy();
		Call(connection, 1);
		return *reinterpret_cast<uint*>(reinterpret_cast<char*>(connection) + 0x68);
	}

	/** @brief Closes a connection, if the player was not kicked before. */
	void Disconnect(uint client)
	{
		if (auto* connection = clientProxyArray[client - 1]) // otherwise the player was kicked
			End(connection);
	}

	/** @brief Finds what the server has sent to a player since the last time. */
	std::vector<Packet> TakePackets(uint client)
	{
		return std::exchange(packets[clientProxyArray[client - 1]], {});
	}
} // namespace FakeNetwork
