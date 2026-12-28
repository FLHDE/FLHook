#include "Hooks/Interface.hpp"
#include "Data/Bases.hpp"

IClientImpl* FakeClient;
IClientImpl* HookClient;
char* OldClient;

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
			memcpy(&Client, &OldClient, sizeof(OldClient));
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
		auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__##name, __VA_ARGS__); \
		if (!skip)                                                                                   \
			retVal = CallClient([&] { return name(__VA_ARGS__); });                                  \
		CallPluginsAfter(HookedCall::IClientImpl__##name, __VA_ARGS__);                              \
		return retVal;                                                                               \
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

CLIENT_FUNCTION(Send_FLPACKET_COMMON_FIREWEAPON, (ClientId client, XFireWeaponInfo& fwi), client, fwi)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATEEQUIP, (ClientId client, XActivateEquip& aq), client, aq)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATECRUISE, (ClientId client, XActivateCruise& aq), client, aq)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATETHRUSTERS, (ClientId client, XActivateThrusters& aq), client, aq)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SETTARGET, (ClientId client, XSetTarget& st), client, st)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_6, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_GOTRADELANE, (ClientId client, XGoTradelane& tl), client, tl)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_STOPTRADELANE, (ClientId client, uint shipId, uint archTradelane1, uint archTradelane2), client, shipId,
    archTradelane1, archTradelane2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_JETTISONCARGO, (ClientId client, XJettisonCargo& jc), client, jc)

/** @brief Called for each packet that the server sends to a player. */
bool IClientImpl::SendPacket(ClientId client, void* _genArg1)
{
	return CallClient([&] { return SendPacket(client, _genArg1); });
}

/** @brief Called when the server starts. */
bool IClientImpl::Startup(uint _genArg1, uint _genArg2)
{
	LoadBases(); // before players can connect
	return CallClient([&] { return Startup(_genArg1, _genArg2); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(void, nullsub, (uint _genArg1), _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_LOGINRESPONSE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_CHARACTERINFO, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_CHARSELECTVERIFIED, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)

/** @brief Called when the server stops. */
void IClientImpl::Shutdown()
{
	CallClient([&] { Shutdown(); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(bool, CDPClientProxy__Disconnect, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(uint, CDPClientProxy__GetSendQSize, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(uint, CDPClientProxy__GetSendQBytes, (ClientId client), client)

/** @brief Finds how much of the connection of a player is in use. */
double IClientImpl::CDPClientProxy__GetLinkSaturation(ClientId client)
{
	auto [retVal, skip] = CallPluginsBefore<double>(HookedCall::IClientImpl__CDPClientProxy__GetLinkSaturation, client);
	if (!skip)
		retVal = CallClient([&] { return CDPClientProxy__GetLinkSaturation(client); });
	CallPluginsAfter(HookedCall::IClientImpl__CDPClientProxy__GetLinkSaturation, client);
	return retVal;
}

CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETSHIPARCH, (ClientId client, uint shipArch), client, shipArch)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETHULLSTATUS, (ClientId client, float status), client, status)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETCOLLISIONGROUPS, (ClientId client, st6::list<XCollision>& collisionGroupList), client, collisionGroupList)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETEQUIPMENT, (ClientId client, st6::vector<EquipDesc>& equipmentVector), client, equipmentVector)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_26, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETADDITEM, (ClientId client, FLPACKET_UNKNOWN& _genArg1, FLPACKET_UNKNOWN& _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_28, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETSTARTROOM, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYCHARACTER, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATECHAR, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETECHARLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFSCRIPTBEHAVIOR, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYSCRIPTBEHAVIOR, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETESCRIPTBEHAVIORLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_36, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_37, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETEAMBIENTSCRIPTLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYMISSIONCOMPUTER, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETEMISSIONCOMPUTERLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFMISSIONVENDORACCEPTANCE, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFMISSIONVENDORWHYEMPTY, (ClientId client, uint reason), client, reason)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_44, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATENEWSBROADCAST, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETENEWSBROADCASTLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATESOLAR, (ClientId client, FLPACKET_CREATESOLAR& solar), client, solar)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATESHIP, (ClientId client, FLPACKET_CREATESHIP& ship), client, ship)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATELOOT, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATEMINE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATEGUIDED, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATECOUNTER, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_53, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_54, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)

/** @brief Tells a player where a ship is. */
bool IClientImpl::Send_FLPACKET_COMMON_UPDATEOBJECT(ClientId client, SSPObjUpdateInfo& update)
{
	auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__Send_FLPACKET_COMMON_UPDATEOBJECT, client, update);
	if (!skip)
		retVal = CallClient([&] { return Send_FLPACKET_COMMON_UPDATEOBJECT(client, update); });
	CallPluginsAfter(HookedCall::IClientImpl__Send_FLPACKET_COMMON_UPDATEOBJECT, client, update);
	return retVal;
}

CLIENT_FUNCTION(Send_FLPACKET_SERVER_DESTROYOBJECT, (ClientId client, FLPACKET_DESTROYOBJECT& destroy), client, destroy)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_ACTIVATEOBJECT, (ClientId client, XActivateEquip& aq), client, aq)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_SYSTEM_SWITCH_OUT, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_SYSTEM_SWITCH_IN, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_LAND, (ClientId client, FLPACKET_LAND& land), client, land)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_LAUNCH, (ClientId client, FLPACKET_LAUNCH& launch), client, launch)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_REQUESTCREATESHIPRESP, (ClientId client, bool response, uint shipId), client, response, shipId)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_63, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)

/** @brief Tells a player that something is damaged. */
bool IClientImpl::Send_FLPACKET_SERVER_DAMAGEOBJECT(ClientId client, uint objId, DamageList& dmgList)
{
	return CallClient([&] { return Send_FLPACKET_SERVER_DAMAGEOBJECT(client, objId, dmgList); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_ITEMTRACTORED, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_USE_ITEM, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETREPUTATION, (ClientId client, FLPACKET_SETREPUTATION& rep), client, rep)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_68, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SENDCOMM,
    (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3, uint _genArg4, uint _genArg5, uint _genArg6, uint _genArg7, uint _genArg8, uint _genArg9,
        uint _genArg10, uint _genArg11, uint _genArg12, uint _genArg13, uint _genArg14, uint _genArg15, uint _genArg16, uint _genArg17, uint _genArg18,
        uint _genArg19, uint _genArg20, uint _genArg21, uint _genArg22),
    client, _genArg1, _genArg2, _genArg3, _genArg4, _genArg5, _genArg6, _genArg7, _genArg8, _genArg9, _genArg10, _genArg11, _genArg12, _genArg13, _genArg14,
    _genArg15, _genArg16, _genArg17, _genArg18, _genArg19, _genArg20, _genArg21, _genArg22)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_70, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SET_MISSION_MESSAGE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_72, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETMISSIONOBJECTIVES, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_74, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_75, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_MARKOBJ, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_77, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETCASH, (ClientId client, uint cash), client, cash)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_79, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_80, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_81, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_82, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_83, (ClientId client, char* _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_REQUEST_RETURNED, (ClientId client, uint shipId, uint flag, uint _genArg1, uint _genArg2), client,
    shipId, flag, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_85, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_86, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)
CLIENT_FUNCTION_WITHOUT_HOOK(
    bool, Send_FLPACKET_SERVER_OBJECTCARGOUPDATE, (SObjectCargoUpdate & cargoUpdate, uint iDunno1, uint iDunno2), cargoUpdate, iDunno1, iDunno2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_BURNFUSE, (ClientId client, FLPACKET_BURNFUSE& burnFuse), client, burnFuse)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_89, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_90, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_91, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_WEAPON_GROUP, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_VISITED_STATE, (ClientId client, uint objHash, int state), client, objHash, state)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_BEST_PATH, (ClientId client, uint objHash, int _genArg2), client, objHash, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_PLAYER_STATS, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_96, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_GROUP_POSITIONS, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_MISSION_LOG, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_INTERFACE_STATE, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_100, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_101, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_102, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_103, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_104, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_105, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_106, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_107, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_PLAYER_TRADE, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_109, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SCANNOTIFY, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(
    Send_FLPACKET_SERVER_PLAYERLIST, (ClientId client, wchar_t* characterName, uint _genArg2, char _genArg3), client, characterName, _genArg2, _genArg3)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_112, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_PLAYERLIST_2, (ClientId client), client)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_6, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_7, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_2, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_3, (ClientId client, uint targetId, uint rank), client, targetId, rank)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_4, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_5, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_121, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(
    bool, Send_FLPACKET_SERVER_FORMATION_UPDATE, (ClientId client, uint shipId, Vector& formationOffset), client, shipId, formationOffset)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_123, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3, uint _genArg4, uint _genArg5, uint _genArg6),
    client, _genArg1, _genArg2, _genArg3, _genArg4, _genArg5, _genArg6)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_124, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_125, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(int, unknown_126, (char* _genArg1), _genArg1)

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
