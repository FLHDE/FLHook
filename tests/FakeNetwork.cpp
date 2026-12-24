#include "FakeNetwork.hpp"

#include <FLHook/Hooks/PatchList.hpp>

#include <iostream>

namespace FakeNetwork
{
	static PatchList fakes;
	static std::map<CDPClientProxy*, std::vector<Packet>> packets;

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

	//! All players have the same address. Only the functions of DirectPlay that FLHook calls do something.
	class DirectPlay
	{
		static HRESULT __stdcall GetClientAddress(DirectPlay* self, uint, DirectPlay** address, ulong)
		{
			*address = self;
			return S_OK;
		}

		static HRESULT __stdcall GetComponentByName(DirectPlay*, const wchar_t*, wchar_t* value, ulong*, ulong*)
		{
			wcscpy_s(value, 16, L"127.0.0.1");
			return S_OK;
		}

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
		void** const* Get() { return &table_; }
	};

	static CDPServer* __fastcall CreateServer(CDPServer* server, Unused)
	{
		static DirectPlay directPlay;
		reinterpret_cast<void**>(server)[1] = const_cast<void***>(directPlay.Get());
		*reinterpret_cast<CDPServer**>(GetProcAddress(GetModuleHandleA("dalib.dll"), "?m_pServer@CDPServer@@1PAV1@A")) = server;
		return server;
	}

	static bool __fastcall Send(CDPClientProxy* connection, Unused, const std::byte* data, ulong size)
	{
		packets[connection].emplace_back(data, data + size);
		return true;
	}

	static bool __fastcall Close(CDPClientProxy* connection, Unused)
	{
		packets.erase(connection);
		return true;
	}

	static bool __stdcall Accept(void*)
	{
		return true;
	}
	static bool __stdcall AcceptTwo(void*, ulong)
	{
		return true;
	}
	static void __stdcall Ignore(void*)
	{
	}

	static bool __fastcall GetStatistics(CDPClientProxy*, Unused, DPN_CONNECTION_INFO* statistics)
	{
		*statistics = {};
		statistics->dwRoundTripLatencyMS = 50;
		return true;
	}

	//! The game shows some errors in a window
	static int WINAPI PrintMessage(HWND, const char* text, const char* title, UINT)
	{
		std::cerr << title << ": " << text << "\n";
		return IDIGNORE;
	}

	void Install()
	{
		const auto* game = "dalib.dll";
		Replace(game, "??0CDPServer@@QAE@XZ", CreateServer);
		Replace(game, "?BeginHosting@CDPServer@@QAE_NI@Z", Accept);
		Replace(game, "?SetMaxPlayers@CDPServer@@QAEXH@Z", Ignore);
		Replace(game, "?SetPassword@CDPServer@@QAEXPBG@Z", Ignore);
		Replace(game, "?SetSessionName@CDPServer@@QAEXPBG@Z", Ignore);
		Replace(game, "?SetEnumResponse@CDPServer@@QAE_NPAXK@Z", AcceptTwo);
		Replace(game, "?DispatchMsgs@CDPServer@@QAEXXZ", +[] {});
		Replace(game, "?Send@CDPClientProxy@@QAE_NPAXK@Z", Send);
		Replace(game, "?Disconnect@CDPClientProxy@@QAE_NXZ", Close);
		Replace(game, "?GetConnectionStats@CDPClientProxy@@QAE_NPAU_DPN_CONNECTION_INFO@@@Z", GetStatistics);
		Replace(game, "?GetLinkSaturation@CDPClientProxy@@QAENXZ", +[] { return 0.0; });
		Replace(game, "?GetSendQBytes@CDPClientProxy@@QAEIXZ", +[] { return 0u; });
		Replace(game, "?GetSendQSize@CDPClientProxy@@QAEIXZ", +[] { return 0u; });
		Replace("user32.dll", "MessageBoxA", PrintMessage);
	}

	//! Calls one of the virtual functions that the game calls when DirectPlay has a new connection or has lost one
	static void Call(CDPClientProxy* connection, int function)
	{
		const auto* functions = *reinterpret_cast<void***>(connection);
		reinterpret_cast<void(__fastcall*)(CDPClientProxy*, Unused, void*)>(functions[function])(connection, nullptr, nullptr);
	}

	uint Connect()
	{
		auto* connection = cdpSrv->CreateClientProxy();
		Call(connection, 1);
		return *reinterpret_cast<uint*>(reinterpret_cast<char*>(connection) + 0x68);
	}

	void Disconnect(uint client)
	{
		if (auto* connection = clientProxyArray[client - 1]) // otherwise the player was kicked
			Call(connection, 2);
	}

	std::vector<Packet> TakePackets(uint client)
	{
		return std::exchange(packets[clientProxyArray[client - 1]], {});
	}
} // namespace FakeNetwork
