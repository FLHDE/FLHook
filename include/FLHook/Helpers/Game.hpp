#pragma once

// Where the parts of the game are in memory

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Memory.hpp>

#include <optional>
#include <string>
#include <vector>

// The server and its DLLs
extern DLL HANDLE flServerExe;
extern DLL HMODULE serverDll;
extern DLL HMODULE commonDll;
extern DLL HMODULE remoteClientDll;
extern DLL HMODULE dpnetDll;
extern DLL HMODULE dalibDll;
extern DLL HMODULE contentDll;

/** @brief Finds an address in server.dll. The argument is the distance from where it was loaded. */
#define SRV_ADDR(a) ModuleAddress(serverDll, a)
/** @brief Finds an address in dalib.dll. The argument is the distance from where it was loaded. */
#define DALIB_ADDR(a) ModuleAddress(dalibDll, a)
/** @brief Finds an address in FLServer.exe. The argument is the distance from where it was loaded. */
#define FLSERVER_ADDR(a) ModuleAddress(flServerExe, a)
/** @brief Finds an address in content.dll. The argument is the distance from where it was loaded. */
#define CONTENT_ADDR(a) ModuleAddress(contentDll, a)
/** @brief Finds an address in common.dll. The argument is the distance from where it was loaded. */
#define COMMON_ADDR(a) ModuleAddress(commonDll, a)
/** @brief Finds an address in remoteclient.dll. The argument is the distance from where it was loaded. */
#define RC_ADDR(a) ModuleAddress(remoteClientDll, a)

using SendChatMsgFunction = void(__stdcall*)(uint id, uint to, uint size, void* rdl);
using CRCAntiCheatFunction = void(__stdcall*)();
using GetFLNameFunction = int(__cdecl*)(char* buffer, const wchar_t* text);
using GetShipInspectFunction = bool(__cdecl*)(uint& ship, class IObjInspectImpl*& inspect, uint& unknown);

// Objects and functions of the game
extern DLL CDPServer* directPlayServer;
extern DLL GetShipInspectFunction GetShipInspect;
extern DLL char* flServerData;
extern DLL CDPClientProxy** clientProxyArray;
extern DLL SendChatMsgFunction RCSendChatMsg;
extern DLL CRCAntiCheatFunction CRCAntiCheat;
extern DLL IClientImpl* fakeClient;
extern DLL IClientImpl* hookClient;
extern DLL char* oldClient;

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
 * @brief Finds a faction.
 * @param nickname The nickname of the faction.
 * @return The faction, or nothing if there is none with this nickname.
 */
DLL std::optional<uint> FindFaction(const std::string& nickname);

/**
 * @brief Checks whether there is a loadout.
 * @param nickname The nickname of the loadout.
 * @return True if that is the case.
 */
DLL bool IsLoadout(const std::string& nickname);

/**
 * @brief Finds the object of a ship or a solar, for what the functions of pub do not offer. Use it at once, because the server can remove it at any time.
 * @param spaceId The ship or solar.
 * @return The object, or null if there is none.
 */
DLL CEqObj* FindObject(uint spaceId);

/**
 * @brief Finds the object of a ship. Use it at once, because the server can remove it at any time.
 * @param spaceId The ship.
 * @return The object, or null if there is none or if it is no ship.
 */
DLL CShip* FindShip(uint spaceId);

/**
 * @brief Finds the equipment of a ship or a solar.
 * @param object The object.
 * @return Everything that is mounted, and the cargo.
 */
inline CEquipManager& GetEquipment(CEqObj& object)
{
	return *reinterpret_cast<CEquipManager*>(reinterpret_cast<char*>(&object) + 0xE4);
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
