#include "Hooks/Interface.hpp"
#include "Data/Bases.hpp"
#include "Fixes/Fixes.hpp"
#include "Helpers/Player/Player.hpp"

IClientImpl* fakeClient;
IClientImpl* hookClient;
char* oldClient;

/**
 * @brief Calls a function of the client interface. FLHook has replaced the table of functions of that object, so the original table is put back during the
 * call.
 * @param call Calls the function.
 * @return What the function returns.
 */
template<typename F>
auto CallClient(const F& call)
{
	/** @brief The table with the functions of the client, before FLHook has changed it. */
	struct OriginalTable
	{
		char* hookedTable {};

		OriginalTable()
		{
			memcpy(&hookedTable, &Client, sizeof(hookedTable));
			memcpy(&Client, &oldClient, sizeof(oldClient));
		}
		~OriginalTable() { memcpy(&Client, &hookedTable, sizeof(hookedTable)); }
	} originalTable;

	return call();
}

/**
 * @brief Writes a function that sends something to a player, and calls the plugins before and after it.
 * @param name The name of the function.
 * @param parameters Its parameters in brackets. Their names follow.
 */
#define CLIENT_FUNCTION(name, parameters, ...)                                                       \
	bool IClientImpl::name parameters                                                                \
	{                                                                                                \
		LOG_CALL(__VA_ARGS__);                                                                       \
		auto [result, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__##name, __VA_ARGS__); \
		if (!skip)                                                                                   \
			result = CallClient([&] { return name(__VA_ARGS__); });                                  \
		CallPluginsAfter(HookedCall::IClientImpl__##name, __VA_ARGS__);                              \
		return result;                                                                               \
	}

/**
 * @brief Writes a function that sends something to a player. Plugins don't get to know about it.
 * @param returnType What the function returns.
 * @param name The name of the function.
 * @param parameters Its parameters in brackets. Their names follow.
 */
#define CLIENT_FUNCTION_WITHOUT_HOOK(returnType, name, parameters, ...) \
	returnType IClientImpl::name parameters                             \
	{                                                                   \
		LOG_CALL(__VA_ARGS__);                                          \
		return CallClient([&] { return name(__VA_ARGS__); });           \
	}

CLIENT_FUNCTION(Send_FLPACKET_COMMON_FIREWEAPON, (ClientId client, XFireWeaponInfo& weaponInfo), client, weaponInfo)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATEEQUIP, (ClientId client, XActivateEquip& equip), client, equip)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATECRUISE, (ClientId client, XActivateCruise& cruise), client, cruise)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATETHRUSTERS, (ClientId client, XActivateThrusters& thrusters), client, thrusters)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SETTARGET, (ClientId client, XSetTarget& target), client, target)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_6, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_GOTRADELANE, (ClientId client, XGoTradelane& tradelane), client, tradelane)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_STOPTRADELANE, (ClientId client, uint shipId, uint tradelaneRing1, uint tradelaneRing2), client, shipId,
    tradelaneRing1, tradelaneRing2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_JETTISONCARGO, (ClientId client, XJettisonCargo& cargo), client, cargo)

/**
 * @brief Called for each packet that the server sends to a player.
 * @param client The client ID of the player.
 * @param unknown1 The packet.
 * @return Whether the packet was sent.
 */
bool IClientImpl::SendPacket(ClientId client, void* unknown1)
{
	return CallClient([&] { return SendPacket(client, unknown1); });
}

/**
 * @brief Called when the server starts.
 * @param unknown1 Not known.
 * @param unknown2 Not known.
 * @return Whether it worked.
 */
bool IClientImpl::Startup(uint unknown1, uint unknown2)
{
	LoadBases(); // before players can connect
	return CallClient([&] { return Startup(unknown1, unknown2); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(void, nullsub, (uint unknown1), unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_LOGINRESPONSE, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_CHARACTERINFO, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_CHARSELECTVERIFIED, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)

/** @brief Called when the server stops. */
void IClientImpl::Shutdown()
{
	CallClient([&] { Shutdown(); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(bool, CDPClientProxy__Disconnect, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(uint, CDPClientProxy__GetSendQSize, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(uint, CDPClientProxy__GetSendQBytes, (ClientId client), client)

/**
 * @brief Finds how much of the connection of a player is in use.
 * @param client The client ID of the player.
 * @return How much it is.
 */
double IClientImpl::CDPClientProxy__GetLinkSaturation(ClientId client)
{
	auto [result, skip] = CallPluginsBefore<double>(HookedCall::IClientImpl__CDPClientProxy__GetLinkSaturation, client);
	if (!skip)
		result = CallClient([&] { return CDPClientProxy__GetLinkSaturation(client); });
	CallPluginsAfter(HookedCall::IClientImpl__CDPClientProxy__GetLinkSaturation, client);
	return result;
}

CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETSHIPARCH, (ClientId client, uint shipArch), client, shipArch)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETHULLSTATUS, (ClientId client, float status), client, status)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETCOLLISIONGROUPS, (ClientId client, st6::list<XCollision>& collisionGroupList), client, collisionGroupList)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETEQUIPMENT, (ClientId client, st6::vector<EquipDesc>& equipmentVector), client, equipmentVector)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_26, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETADDITEM, (ClientId client, FLPACKET_UNKNOWN& unknown1, FLPACKET_UNKNOWN& unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_28, (ClientId client, uint unknown1, uint unknown2, uint unknown3), client, unknown1, unknown2, unknown3)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETSTARTROOM, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYCHARACTER, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATECHAR, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETECHARLIST, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFSCRIPTBEHAVIOR, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYSCRIPTBEHAVIOR, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETESCRIPTBEHAVIORLIST, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_36, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_37, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETEAMBIENTSCRIPTLIST, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYMISSIONCOMPUTER, (ClientId client, uint base, uint mission), client, base, mission)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER, (ClientId client, void* offer, uint size), client, offer, size)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_GFCOMPLETEMISSIONCOMPUTERLIST, (ClientId client, uint base), client, base)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFMISSIONVENDORACCEPTANCE, (ClientId client, void* answer, uint size), client, answer, size)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFMISSIONVENDORWHYEMPTY, (ClientId client, uint reason), client, reason)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_44, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATENEWSBROADCAST, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETENEWSBROADCASTLIST, (ClientId client, uint unknown1), client, unknown1)

/**
 * @brief Tells a player about a solar that comes into view, and whether its shield is up.
 * @param client The client ID of the player.
 * @param solar The solar.
 * @return Whether the packet was sent.
 */
bool IClientImpl::Send_FLPACKET_SERVER_CREATESOLAR(ClientId client, FLPACKET_CREATESOLAR& solar)
{
	LOG_CALL(client, solar);
	auto [result, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATESOLAR, client, solar);
	if (!skip)
	{
		result = CallClient([&] { return Send_FLPACKET_SERVER_CREATESOLAR(client, solar); });
		Fixes::SendShield(client, solar.iSpaceId);
	}
	CallPluginsAfter(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATESOLAR, client, solar);
	return result;
}

/**
 * @brief Tells a player about a ship that comes into view, and whether its shield is up and its cruise engine is on.
 * @param client The client ID of the player.
 * @param ship The ship.
 * @return Whether the packet was sent.
 */
bool IClientImpl::Send_FLPACKET_SERVER_CREATESHIP(ClientId client, FLPACKET_CREATESHIP& ship)
{
	LOG_CALL(client, ship);
	auto [result, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATESHIP, client, ship);
	if (!skip)
	{
		result = CallClient([&] { return Send_FLPACKET_SERVER_CREATESHIP(client, ship); });
		Fixes::SendShield(client, ship.iSpaceId);
		Fixes::SendCruise(client, ship.iSpaceId);
	}
	CallPluginsAfter(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATESHIP, client, ship);
	return result;
}

CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATELOOT, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATEMINE, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATEGUIDED, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATECOUNTER, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_53, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_54, (ClientId client, uint unknown1, uint unknown2, uint unknown3), client, unknown1, unknown2, unknown3)

/**
 * @brief Tells a player where a ship is.
 * @param client The client ID of the player.
 * @param update The ship, its position and its speed.
 * @return Whether the packet was sent.
 */
bool IClientImpl::Send_FLPACKET_COMMON_UPDATEOBJECT(ClientId client, SSPObjUpdateInfo& update)
{
	auto [result, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__Send_FLPACKET_COMMON_UPDATEOBJECT, client, update);
	if (!skip)
		result = CallClient([&] { return Send_FLPACKET_COMMON_UPDATEOBJECT(client, update); });
	CallPluginsAfter(HookedCall::IClientImpl__Send_FLPACKET_COMMON_UPDATEOBJECT, client, update);
	return result;
}

CLIENT_FUNCTION(Send_FLPACKET_SERVER_DESTROYOBJECT, (ClientId client, FLPACKET_DESTROYOBJECT& destroy), client, destroy)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_ACTIVATEOBJECT, (ClientId client, XActivateEquip& equip), client, equip)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_SYSTEM_SWITCH_OUT, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_SYSTEM_SWITCH_IN, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_LAND, (ClientId client, FLPACKET_LAND& land), client, land)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_LAUNCH, (ClientId client, FLPACKET_LAUNCH& launch), client, launch)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_REQUESTCREATESHIPRESP, (ClientId client, bool response, uint shipId), client, response, shipId)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_63, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)

/**
 * @brief Tells a player that something is damaged.
 * @param client The client ID of the player.
 * @param objectId What is damaged.
 * @param damageList The damage of each part.
 * @return Whether the packet was sent.
 */
bool IClientImpl::Send_FLPACKET_SERVER_DAMAGEOBJECT(ClientId client, uint objectId, DamageList& damageList)
{
	return CallClient([&] { return Send_FLPACKET_SERVER_DAMAGEOBJECT(client, objectId, damageList); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_ITEMTRACTORED, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_USE_ITEM, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETREPUTATION, (ClientId client, FLPACKET_SETREPUTATION& reputation), client, reputation)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_68, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SENDCOMM,
    (ClientId client, uint unknown1, uint unknown2, uint unknown3, uint unknown4, uint unknown5, uint unknown6, uint unknown7, uint unknown8, uint unknown9,
        uint unknown10, uint unknown11, uint unknown12, uint unknown13, uint unknown14, uint unknown15, uint unknown16, uint unknown17, uint unknown18,
        uint unknown19, uint unknown20, uint unknown21, uint unknown22),
    client, unknown1, unknown2, unknown3, unknown4, unknown5, unknown6, unknown7, unknown8, unknown9, unknown10, unknown11, unknown12, unknown13, unknown14,
    unknown15, unknown16, unknown17, unknown18, unknown19, unknown20, unknown21, unknown22)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_70, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SET_MISSION_MESSAGE, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_72, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETMISSIONOBJECTIVES, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_74, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_75, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_MARKOBJ, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_77, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETCASH, (ClientId client, uint cash), client, cash)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_79, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_80, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_81, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_82, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_83, (ClientId client, char* unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_REQUEST_RETURNED, (ClientId client, uint shipId, uint flag, uint unknown1, uint unknown2), client,
    shipId, flag, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_85, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_86, (ClientId client, uint unknown1, uint unknown2, uint unknown3), client, unknown1, unknown2, unknown3)
CLIENT_FUNCTION_WITHOUT_HOOK(
    bool, Send_FLPACKET_SERVER_OBJECTCARGOUPDATE, (SObjectCargoUpdate & cargoUpdate, uint unknown1, uint unknown2), cargoUpdate, unknown1, unknown2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_BURNFUSE, (ClientId client, FLPACKET_BURNFUSE& burnFuse), client, burnFuse)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_89, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_90, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_91, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_WEAPON_GROUP, (ClientId client, uint unknown1, int unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_VISITED_STATE, (ClientId client, uint objectHash, int state), client, objectHash, state)

/**
 * @brief Called when the game has found the best path that a player or FLHook has asked for. If it was FLHook, the player is not told about it.
 * @param client The client ID of the player.
 * @param path The path.
 * @param size How many bytes it has.
 * @return Whether it worked.
 */
bool IClientImpl::Send_FLPACKET_COMMON_REQUEST_BEST_PATH(ClientId client, BestPathInfo* path, int size)
{
	LOG_CALL(client, path, size);
	return Hk::Player::KeepBestPath(*path) || CallClient([&] { return Send_FLPACKET_COMMON_REQUEST_BEST_PATH(client, path, size); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_PLAYER_STATS, (ClientId client, uint unknown1, int unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_96, (ClientId client, uint unknown1, uint unknown2, uint unknown3), client, unknown1, unknown2, unknown3)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_GROUP_POSITIONS, (ClientId client, uint unknown1, int unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_MISSION_LOG, (ClientId client, uint unknown1, int unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_INTERFACE_STATE, (ClientId client, uint unknown1, int unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_100, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_101, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_102, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_103, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_104, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_105, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_106, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_107, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_PLAYER_TRADE, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_109, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SCANNOTIFY, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION(
    Send_FLPACKET_SERVER_PLAYERLIST, (ClientId client, wchar_t* characterName, uint unknown2, char unknown3), client, characterName, unknown2, unknown3)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_112, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_PLAYERLIST_2, (ClientId client), client)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_6, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_7, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE, (ClientId client, FLPACKET_UNKNOWN& unknown1), client, unknown1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_2, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_3, (ClientId client, uint targetId, uint rank), client, targetId, rank)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_4, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_5, (ClientId client, uint unknown1, uint unknown2), client, unknown1, unknown2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_121, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(
    bool, Send_FLPACKET_SERVER_FORMATION_UPDATE, (ClientId client, uint shipId, Vector& formationOffset), client, shipId, formationOffset)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_123, (ClientId client, uint unknown1, uint unknown2, uint unknown3, uint unknown4, uint unknown5, uint unknown6),
    client, unknown1, unknown2, unknown3, unknown4, unknown5, unknown6)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_124, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_125, (ClientId client, uint unknown1), client, unknown1)
CLIENT_FUNCTION_WITHOUT_HOOK(int, unknown_126, (char* unknown1), unknown1)

/**
 * @brief Handles all messages that have arrived. This doesn't call a function of the original object, because that would call the functions of the server
 * without FLHook.
 * @return Always true.
 */
bool IClientImpl::DispatchMsgs()
{
	cdpServer->DispatchMsgs(); // the functions of IServerImpl and IClientImpl are called from here
	return true;
}
