#pragma once

// Where the parts of the game are in memory

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Memory.hpp>

#include <string>
#include <vector>

// The server and its DLLs
extern DLL HANDLE hProcFL;
extern DLL HMODULE hModServer;
extern DLL HMODULE hModCommon;
extern DLL HMODULE hModRemoteClient;
extern DLL HMODULE hModDPNet;
extern DLL HMODULE hModDaLib;
extern DLL HMODULE hModContent;

/** @brief Finds an address in server.dll. The argument is the distance from where it was loaded. */
#define SRV_ADDR(a) ModuleAddress(hModServer, a)
/** @brief Finds an address in dalib.dll. The argument is the distance from where it was loaded. */
#define DALIB_ADDR(a) ModuleAddress(hModDaLib, a)
/** @brief Finds an address in FLServer.exe. The argument is the distance from where it was loaded. */
#define FLSERVER_ADDR(a) ModuleAddress(hProcFL, a)
/** @brief Finds an address in content.dll. The argument is the distance from where it was loaded. */
#define CONTENT_ADDR(a) ModuleAddress(hModContent, a)
/** @brief Finds an address in common.dll. The argument is the distance from where it was loaded. */
#define COMMON_ADDR(a) ModuleAddress(hModCommon, a)
/** @brief Finds an address in remoteclient.dll. The argument is the distance from where it was loaded. */
#define RC_ADDR(a) ModuleAddress(hModRemoteClient, a)

using _RCSendChatMsg = void(__stdcall*)(uint iId, uint iTo, uint iSize, void* pRDL);
using _CRCAntiCheat = void(__stdcall*)();
using _GetFLName = int(__cdecl*)(char* szBuf, const wchar_t* wszStr);
using _GetShipInspect = bool(__cdecl*)(uint& ship, class IObjInspectImpl*& inspect, uint& iDunno);

// Objects and functions of the game
extern DLL CDPServer* cdpSrv;
extern DLL _GetShipInspect GetShipInspect;
extern DLL char* g_FLServerDataPtr;
extern DLL CDPClientProxy** clientProxyArray;
extern DLL _RCSendChatMsg RCSendChatMsg;
extern DLL _CRCAntiCheat CRCAntiCheat;
extern DLL IClientImpl* FakeClient;
extern DLL IClientImpl* HookClient;
extern DLL char* OldClient;

/**
 * @brief Finds the IDs of things, for example from the settings.
 * @param nicknames Their nicknames.
 * @return The IDs.
 */
inline std::vector<uint> CreateIDs(const std::vector<std::string>& nicknames)
{
	std::vector<uint> ids;
	ids.reserve(nicknames.size());
	for (const auto& nickname : nicknames)
		ids.push_back(CreateID(nickname.c_str()));
	return ids;
}

/**
 * @brief Finds the window of the server itself.
 * @return The window.
 */
inline HWND GetFLServerHwnd()
{
	// The window is a member of an object, to which there is a pointer in the memory of the server
	const auto* object = *reinterpret_cast<char* const*>(FLSERVER_ADDR(0x26C78));
	return *reinterpret_cast<const HWND*>(object + 32);
}
