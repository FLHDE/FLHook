#include "Hooks/Interface.hpp"

/**
 * @brief Writes a hook that only calls the plugins, and the function of the server in between. This is for functions whose arguments have other types than
 * those of the server.
 * @param name The name of the function.
 * @param parameters Its parameters in brackets.
 * @param serverCall The call of the server. The names of the parameters follow.
 */
#define SERVER_FUNCTION_AS(name, parameters, serverCall, ...)                       \
	void __stdcall name parameters                                                  \
	{                                                                               \
		LOG_CALL(__VA_ARGS__);                                                      \
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__##name, __VA_ARGS__)) \
			CALL_SERVER(serverCall);                                                \
		CallPluginsAfter(HookedCall::IServerImpl__##name, __VA_ARGS__);             \
	}

/**
 * @brief Writes a hook that only calls the plugins, and the function of the server in between.
 * @param name The name of the function.
 * @param parameters Its parameters in brackets. Their names follow.
 */
#define SERVER_FUNCTION(name, parameters, ...) SERVER_FUNCTION_AS(name, parameters, Server.name(__VA_ARGS__), __VA_ARGS__)

namespace IServerImplHook
{
	// The game calls these when players do what the name says. FLHook itself does nothing there. Those for which it does more are in the other files of this
	// folder. Nobody knows what the parameters called unknown are for.
	SERVER_FUNCTION(SetTarget, (ClientId client, XSetTarget const& target), client, target)
	SERVER_FUNCTION(TractorObjects, (ClientId client, XTractorObjects const& to), client, to)
	SERVER_FUNCTION(JettisonCargo, (ClientId client, XJettisonCargo const& cargo), client, cargo)
	SERVER_FUNCTION(CreateNewCharacter, (SCreateCharacterInfo const& unknown1, ClientId client), unknown1, client)
	SERVER_FUNCTION(DestroyCharacter, (CHARACTER_ID const& unknown1, ClientId client), unknown1, client)
	SERVER_FUNCTION(ReqShipArch, (uint archId, ClientId client), archId, client)
	SERVER_FUNCTION(ReqHullStatus, (float status, ClientId client), status, client)
	SERVER_FUNCTION(ReqCollisionGroups, (st6::list<CollisionGroupDesc> const& collisionGroups, ClientId client), collisionGroups, client)
	SERVER_FUNCTION(ReqEquipment, (EquipDescList const& equipment, ClientId client), equipment, client)
	SERVER_FUNCTION(ReqAddItem, (uint goodId, char const* hardpoint, int count, float status, bool mounted, ClientId client), goodId, hardpoint, count, status,
	    mounted, client)
	SERVER_FUNCTION(ReqRemoveItem, (ushort slotId, int count, ClientId client), slotId, count, client)
	SERVER_FUNCTION(ReqModifyItem, (ushort slotId, char const* hardpoint, int count, float status, bool mounted, ClientId client), slotId, hardpoint, count,
	    status, mounted, client)
	SERVER_FUNCTION(ReqSetCash, (int cash, ClientId client), cash, client)
	SERVER_FUNCTION(ReqChangeCash, (int cashAdd, ClientId client), cashAdd, client)
	SERVER_FUNCTION(LocationEnter, (uint locationId, ClientId client), locationId, client)
	SERVER_FUNCTION(LocationExit, (uint locationId, ClientId client), locationId, client)
	SERVER_FUNCTION(BaseInfoRequest, (unsigned int unknown1, unsigned int unknown2, bool unknown3), unknown1, unknown2, unknown3)
	SERVER_FUNCTION(LocationInfoRequest, (unsigned int unknown1, unsigned int unknown2, bool unknown3), unknown1, unknown2, unknown3)
	SERVER_FUNCTION(GFObjSelect, (unsigned int unknown1, unsigned int unknown2), unknown1, unknown2)
	SERVER_FUNCTION(GFGoodVaporized, (SGFGoodVaporizedInfo const& vaporizedInfo, ClientId client), vaporizedInfo, client)
	SERVER_FUNCTION(MissionResponse, (unsigned int unknown1, unsigned long unknown2, bool unknown3, ClientId client), unknown1, unknown2, unknown3, client)
	SERVER_FUNCTION(TradeResponse, (unsigned char const* unknown1, int unknown2, ClientId client), unknown1, unknown2, client)
	SERVER_FUNCTION(GFGoodBuy, (SGFGoodBuyInfo const& unknown1, ClientId client), unknown1, client)
	SERVER_FUNCTION(Hail, (unsigned int unknown1, unsigned int unknown2, unsigned int unknown3), unknown1, unknown2, unknown3)
	SERVER_FUNCTION(SPRequestUseItem, (SSPUseItem const& item, ClientId client), item, client)
	SERVER_FUNCTION(SPRequestInvincibility, (uint shipId, bool enable, InvincibilityReason reason, ClientId client), shipId, enable, reason, client)
	SERVER_FUNCTION(RequestEvent, (int eventType, uint shipId, uint dockTarget, uint unknown1, ulong unknown2, ClientId client), eventType, shipId, dockTarget,
	    unknown1, unknown2, client)
	SERVER_FUNCTION(RequestCancel, (int eventType, uint shipId, uint unknown1, ulong unknown2, ClientId client), eventType, shipId, unknown1, unknown2, client)
	SERVER_FUNCTION(MineAsteroid, (uint systemId, Vector const& position, uint crateId, uint lootId, uint count, ClientId client), systemId, position, crateId,
	    lootId, count, client)
	SERVER_FUNCTION(CommComplete, (uint sender, uint receiver, uint line, CommResult result), sender, receiver, line, result)
	SERVER_FUNCTION(RequestCreateShip, (ClientId client), client)
	SERVER_FUNCTION(SPScanCargo, (uint const& unknown1, uint const& unknown2, uint unknown3), unknown1, unknown2, unknown3)
	SERVER_FUNCTION(SetManeuver, (ClientId client, XSetManeuver const& maneuver), client, maneuver)
	SERVER_FUNCTION(InterfaceItemUsed, (uint unknown1, uint unknown2), unknown1, unknown2)
	SERVER_FUNCTION(AbortMission, (ClientId client, uint unknown1), client, unknown1)
	SERVER_FUNCTION_AS(SetWeaponGroup, (ClientId client, uint unknown1, int unknown2),
	    Server.SetWeaponGroup(client, reinterpret_cast<uchar*>(unknown1), unknown2), client, unknown1, unknown2)
	SERVER_FUNCTION_AS(SetVisitedState, (ClientId client, uint objectHash, int state),
	    Server.SetVisitedState(client, reinterpret_cast<uchar*>(objectHash), state), client, objectHash, state)
	SERVER_FUNCTION_AS(RequestBestPath, (ClientId client, BestPathInfo* pathInfo, int bestPathInfoStructSize),
	    Server.RequestBestPath(client, reinterpret_cast<uchar*>(pathInfo), bestPathInfoStructSize), client, pathInfo, bestPathInfoStructSize)
	SERVER_FUNCTION_AS(RequestPlayerStats, (ClientId client, uint unknown1, int unknown2),
	    Server.RequestPlayerStats(client, reinterpret_cast<uchar*>(unknown1), unknown2), client, unknown1, unknown2)
	SERVER_FUNCTION_AS(PopupDialog, (ClientId client, uint buttonClicked), Server.PopUpDialog(client, buttonClicked), client, buttonClicked)
	SERVER_FUNCTION_AS(RequestGroupPositions, (ClientId client, uint unknown1, int unknown2),
	    Server.RequestGroupPositions(client, reinterpret_cast<uchar*>(unknown1), unknown2), client, unknown1, unknown2)
	SERVER_FUNCTION_AS(SetInterfaceState, (ClientId client, uint unknown1, int unknown2),
	    Server.SetInterfaceState(client, reinterpret_cast<uchar*>(unknown1), unknown2), client, unknown1, unknown2)
	SERVER_FUNCTION_AS(RequestRankLevel, (ClientId client, uint unknown1, int unknown2),
	    Server.RequestRankLevel(client, reinterpret_cast<uchar*>(unknown1), unknown2), client, unknown1, unknown2)
	SERVER_FUNCTION(AcceptTrade, (ClientId client, bool unknown1), client, unknown1)
	SERVER_FUNCTION(SetTradeMoney, (ClientId client, ulong unknown1), client, unknown1)
	SERVER_FUNCTION(AddTradeEquip, (ClientId client, EquipDesc const& item), client, item)
	SERVER_FUNCTION(DelTradeEquip, (ClientId client, EquipDesc const& item), client, item)
	SERVER_FUNCTION(RequestTrade, (uint unknown1, uint unknown2), unknown1, unknown2)
	SERVER_FUNCTION(StopTradeRequest, (ClientId client), client)

	/**
	 * @brief Never called by the server, but the table of functions needs it.
	 * @param unknown1 Not known.
	 * @param unknown2 Not known.
	 */
	void __stdcall Dock([[maybe_unused]] uint const& unknown1, [[maybe_unused]] uint const& unknown2)
	{
	}

	const std::vector<ServerFunction> functions = {
	    {FARPROC(SubmitChat), -0x008},
	    {FARPROC(FireWeapon), 0x000},
	    {FARPROC(ActivateEquip), 0x004},
	    {FARPROC(ActivateCruise), 0x008},
	    {FARPROC(ActivateThrusters), 0x00C},
	    {FARPROC(SetTarget), 0x010},
	    {FARPROC(TractorObjects), 0x014},
	    {FARPROC(GoTradelane), 0x018},
	    {FARPROC(StopTradelane), 0x01C},
	    {FARPROC(JettisonCargo), 0x020},
	    {FARPROC(DisConnect), 0x040},
	    {FARPROC(OnConnect), 0x044},
	    {FARPROC(Login), 0x048},
	    {FARPROC(CharacterInfoReq), 0x04C},
	    {FARPROC(CharacterSelect), 0x050},
	    {FARPROC(CreateNewCharacter), 0x058},
	    {FARPROC(DestroyCharacter), 0x05C},
	    {FARPROC(ReqShipArch), 0x064},
	    {FARPROC(ReqHullStatus), 0x068},
	    {FARPROC(ReqCollisionGroups), 0x06C},
	    {FARPROC(ReqEquipment), 0x070},
	    {FARPROC(ReqAddItem), 0x078},
	    {FARPROC(ReqRemoveItem), 0x07C},
	    {FARPROC(ReqModifyItem), 0x080},
	    {FARPROC(ReqSetCash), 0x084},
	    {FARPROC(ReqChangeCash), 0x088},
	    {FARPROC(BaseEnter), 0x08C},
	    {FARPROC(BaseExit), 0x090},
	    {FARPROC(LocationEnter), 0x094},
	    {FARPROC(LocationExit), 0x098},
	    {FARPROC(BaseInfoRequest), 0x09C},
	    {FARPROC(LocationInfoRequest), 0x0A0},
	    {FARPROC(GFObjSelect), 0x0A4},
	    {FARPROC(GFGoodVaporized), 0x0A8},
	    {FARPROC(MissionResponse), 0x0AC},
	    {FARPROC(TradeResponse), 0x0B0},
	    {FARPROC(GFGoodBuy), 0x0B4},
	    {FARPROC(GFGoodSell), 0x0B8},
	    {FARPROC(SystemSwitchOutComplete), 0x0BC},
	    {FARPROC(PlayerLaunch), 0x0C0},
	    {FARPROC(LaunchComplete), 0x0C4},
	    {FARPROC(JumpInComplete), 0x0C8},
	    {FARPROC(Hail), 0x0CC},
	    {FARPROC(SPObjUpdate), 0x0D0},
	    {FARPROC(SPMunitionCollision), 0x0D4},
	    {FARPROC(SPObjCollision), 0x0DC},
	    {FARPROC(SPRequestUseItem), 0x0E0},
	    {FARPROC(SPRequestInvincibility), 0x0E4},
	    {FARPROC(RequestEvent), 0x0F0},
	    {FARPROC(RequestCancel), 0x0F4},
	    {FARPROC(MineAsteroid), 0x0F8},
	    {FARPROC(CommComplete), 0x0FC},
	    {FARPROC(RequestCreateShip), 0x100},
	    {FARPROC(SPScanCargo), 0x104},
	    {FARPROC(SetManeuver), 0x108},
	    {FARPROC(InterfaceItemUsed), 0x10C},
	    {FARPROC(AbortMission), 0x110},
	    {FARPROC(SetWeaponGroup), 0x118},
	    {FARPROC(SetVisitedState), 0x11C},
	    {FARPROC(RequestBestPath), 0x120},
	    {FARPROC(RequestPlayerStats), 0x124},
	    {FARPROC(PopupDialog), 0x128},
	    {FARPROC(RequestGroupPositions), 0x12C},
	    {FARPROC(SetInterfaceState), 0x134},
	    {FARPROC(RequestRankLevel), 0x138},
	    {FARPROC(InitiateTrade), 0x13C},
	    {FARPROC(TerminateTrade), 0x140},
	    {FARPROC(AcceptTrade), 0x144},
	    {FARPROC(SetTradeMoney), 0x148},
	    {FARPROC(AddTradeEquip), 0x14C},
	    {FARPROC(DelTradeEquip), 0x150},
	    {FARPROC(RequestTrade), 0x154},
	    {FARPROC(StopTradeRequest), 0x158},
	    {FARPROC(Dock), 0x16C},
	};
} // namespace IServerImplHook
