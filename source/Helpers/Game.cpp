#include "Helpers/Game.hpp"

// Where the server and its DLLs are in memory
HANDLE flServerExe = nullptr;
HMODULE serverDll = nullptr;
HMODULE commonDll = nullptr;
HMODULE remoteClientDll = nullptr;
HMODULE dpnetDll = nullptr;
HMODULE dalibDll = nullptr;
HMODULE contentDll = nullptr;

// Objects and functions that the game does not export
CDPClientProxy** clientProxyArray; // the connection of each client, with its ping and address
CDPServer* directPlayServer;
char* flServerData; // for the load of the server
CRCAntiCheatFunction CRCAntiCheat;
GetShipInspectFunction GetShipInspect;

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
	const HMODULE dll = GetModuleHandle(name.c_str());
	if (!dll)
		throw std::runtime_error(name + ".dll not loaded");
	return dll;
}

/** @brief Finds the DLLs of the game and functions in them. */
void FindGameFunctions()
{
	serverDll = FindModule("server");
	remoteClientDll = FindModule("remoteclient");
	commonDll = FindModule("common");
	dpnetDll = FindModule("dpnet");
	dalibDll = FindModule("dalib");
	contentDll = FindModule("content");

	CRCAntiCheat = reinterpret_cast<CRCAntiCheatFunction>(SRV_ADDR(0x6FAF0));
	GetShipInspect = reinterpret_cast<GetShipInspectFunction>(SRV_ADDR(0x206C0));
}

/** @brief Finds the objects of the game for the connections and the load. */
void FindGameObjects()
{
	char* connections = nullptr;
	ReadProcMem(RC_ADDR(0x43D74), &connections, sizeof(char*));
	clientProxyArray = reinterpret_cast<CDPClientProxy**>(connections + 0x10);
	ReadProcMem(DALIB_ADDR(0xA284), &directPlayServer, sizeof(CDPServer*));
	ReadProcMem(FLSERVER_ADDR(0x277EC), &flServerData, sizeof(char*));
}

/** @brief Finds the functions with which the game allocates memory. */
void FindMemoryFunctions()
{
	const HMODULE library = FindModule("msvcrt");
	st6_malloc = reinterpret_cast<st6_malloc_t>(GetProcAddress(library, "malloc"));
	st6_free = reinterpret_cast<st6_free_t>(GetProcAddress(library, "free"));
}

/** @brief Finds a faction. */
std::optional<uint> FindFaction(const std::string& nickname)
{
	uint faction = UINT_MAX;
	pub::Reputation::GetReputationGroup(faction, nickname.c_str());
	return faction != UINT_MAX ? std::optional(faction) : std::nullopt;
}

/** @brief Checks whether there is a loadout. */
bool IsLoadout(const std::string& nickname)
{
	EquipDescVector loadout; // pub::GetLoadoutID also finds those that do not exist
	pub::GetLoadout(loadout, CreateID(nickname.c_str()));
	return !loadout.equip.empty();
}

/** @brief Finds the object of a ship or a solar, for what the functions of pub do not offer. */
CEqObj* FindObject(uint spaceId)
{
	IObjInspectImpl* inspect = nullptr;
	uint unknown = 0;
	if (!GetShipInspect(spaceId, inspect, unknown) || !inspect)
		return nullptr;
	auto* object = const_cast<CObject*>(inspect->cobject());
	const bool hasEquipment = object && (object->objectClass & CObject::CEQOBJ_MASK) == CObject::CEQOBJ_MASK;
	return hasEquipment ? static_cast<CEqObj*>(object) : nullptr;
}

/** @brief Finds the object of a ship. */
CShip* FindShip(uint spaceId)
{
	auto* object = FindObject(spaceId);
	return object && object->objectClass == CObject::CSHIP_OBJECT ? static_cast<CShip*>(object) : nullptr;
}
