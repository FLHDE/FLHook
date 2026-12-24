#include "Helpers/Game.hpp"

// Where the server and its DLLs are in memory
HANDLE hProcFL = nullptr;
HMODULE hModServer = nullptr;
HMODULE hModCommon = nullptr;
HMODULE hModRemoteClient = nullptr;
HMODULE hModDPNet = nullptr;
HMODULE hModDaLib = nullptr;
HMODULE hModContent = nullptr;

// Objects and functions that the game does not export
CDPClientProxy** clientProxyArray; // the connection of each client, with its ping and address
CDPServer* cdpSrv;
char* g_FLServerDataPtr; // for the load of the server
_CRCAntiCheat CRCAntiCheat;
_GetShipInspect GetShipInspect;

// The game uses another C library than FLHook. What one of them has reserved, the other cannot free.
st6_malloc_t st6_malloc;
st6_free_t st6_free;

/**
 * @brief Finds a DLL that is loaded. Throws an exception if it is not.
 * @param name The name without ".dll".
 * @return The DLL.
 */
static HMODULE FindModule(const std::string& name)
{
	const HMODULE module = GetModuleHandle(name.c_str());
	if (!module)
		throw std::runtime_error(name + ".dll not loaded");
	return module;
}

void FindGame()
{
	hModServer = FindModule("server");
	hModRemoteClient = FindModule("remoteclient");
	hModCommon = FindModule("common");
	hModDPNet = FindModule("dpnet");
	hModDaLib = FindModule("dalib");
	hModContent = FindModule("content");

	char* connections = nullptr;
	ReadProcMem(RC_ADDR(0x43D74), &connections, sizeof(char*));
	clientProxyArray = reinterpret_cast<CDPClientProxy**>(connections + 0x10);
	ReadProcMem(DALIB_ADDR(0xA284), &cdpSrv, sizeof(CDPServer*));
	ReadProcMem(FLSERVER_ADDR(0x277EC), &g_FLServerDataPtr, sizeof(char*));
	CRCAntiCheat = reinterpret_cast<_CRCAntiCheat>(SRV_ADDR(0x6FAF0));
	GetShipInspect = reinterpret_cast<_GetShipInspect>(SRV_ADDR(0x206C0));
}

void FindMemoryFunctions()
{
	const HMODULE library = FindModule("msvcrt");
	st6_malloc = reinterpret_cast<st6_malloc_t>(GetProcAddress(library, "malloc"));
	st6_free = reinterpret_cast<st6_free_t>(GetProcAddress(library, "free"));
}
