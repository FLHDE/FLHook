#include "Hooks/Interface.hpp"

// For functions whose arguments have other types than those of the server
#define SERVER_FUNCTION_AS(name, parameters, serverCall, ...)                       \
	void __stdcall name parameters                                                  \
	{                                                                               \
		LOG_CALL(__VA_ARGS__);                                                      \
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__##name, __VA_ARGS__)) \
			CALL_SERVER(serverCall);                                                \
		CallPluginsAfter(HookedCall::IServerImpl__##name, __VA_ARGS__);             \
	}

#define SERVER_FUNCTION(name, parameters, ...) SERVER_FUNCTION_AS(name, parameters, Server.name(__VA_ARGS__), __VA_ARGS__)

namespace IServerImplHook
{
	SERVER_FUNCTION(SetTarget, (ClientId client, XSetTarget const& st), client, st)
	SERVER_FUNCTION(TractorObjects, (ClientId client, XTractorObjects const& to), client, to)
	SERVER_FUNCTION(JettisonCargo, (ClientId client, XJettisonCargo const& jc), client, jc)
	SERVER_FUNCTION(CreateNewCharacter, (SCreateCharacterInfo const& _genArg1, ClientId client), _genArg1, client)
	SERVER_FUNCTION(DestroyCharacter, (CHARACTER_ID const& _genArg1, ClientId client), _genArg1, client)
	SERVER_FUNCTION(ReqShipArch, (uint archId, ClientId client), archId, client)
	SERVER_FUNCTION(ReqHullStatus, (float status, ClientId client), status, client)
	SERVER_FUNCTION(ReqCollisionGroups, (st6::list<CollisionGroupDesc> const& collisionGroups, ClientId client), collisionGroups, client)
	SERVER_FUNCTION(ReqEquipment, (EquipDescList const& edl, ClientId client), edl, client)
	SERVER_FUNCTION(ReqAddItem, (uint goodId, char const* hardpoint, int count, float status, bool mounted, ClientId client), goodId, hardpoint, count, status,
	    mounted, client)
	SERVER_FUNCTION(ReqRemoveItem, (ushort slotId, int count, ClientId client), slotId, count, client)
	SERVER_FUNCTION(ReqModifyItem, (ushort slotId, char const* hardpoint, int count, float status, bool mounted, ClientId client), slotId, hardpoint, count,
	    status, mounted, client)
	SERVER_FUNCTION(ReqSetCash, (int cash, ClientId client), cash, client)
	SERVER_FUNCTION(ReqChangeCash, (int cashAdd, ClientId client), cashAdd, client)
	SERVER_FUNCTION(LocationEnter, (uint locationId, ClientId client), locationId, client)
	SERVER_FUNCTION(LocationExit, (uint locationId, ClientId client), locationId, client)
	SERVER_FUNCTION(BaseInfoRequest, (unsigned int _genArg1, unsigned int _genArg2, bool _genArg3), _genArg1, _genArg2, _genArg3)
	SERVER_FUNCTION(LocationInfoRequest, (unsigned int _genArg1, unsigned int _genArg2, bool _genArg3), _genArg1, _genArg2, _genArg3)
	SERVER_FUNCTION(GFObjSelect, (unsigned int _genArg1, unsigned int _genArg2), _genArg1, _genArg2)
	SERVER_FUNCTION(GFGoodVaporized, (SGFGoodVaporizedInfo const& gvi, ClientId client), gvi, client)
	SERVER_FUNCTION(MissionResponse, (unsigned int _genArg1, unsigned long _genArg2, bool _genArg3, ClientId client), _genArg1, _genArg2, _genArg3, client)
	SERVER_FUNCTION(TradeResponse, (unsigned char const* _genArg1, int _genArg2, ClientId client), _genArg1, _genArg2, client)
	SERVER_FUNCTION(GFGoodBuy, (SGFGoodBuyInfo const& _genArg1, ClientId client), _genArg1, client)
	SERVER_FUNCTION(Hail, (unsigned int _genArg1, unsigned int _genArg2, unsigned int _genArg3), _genArg1, _genArg2, _genArg3)
	SERVER_FUNCTION(SPRequestUseItem, (SSPUseItem const& ui, ClientId client), ui, client)
	SERVER_FUNCTION(SPRequestInvincibility, (uint shipId, bool enable, InvincibilityReason reason, ClientId client), shipId, enable, reason, client)
	SERVER_FUNCTION(RequestEvent, (int eventType, uint shipId, uint dockTarget, uint _genArg1, ulong _genArg2, ClientId client), eventType, shipId, dockTarget,
	    _genArg1, _genArg2, client)
	SERVER_FUNCTION(RequestCancel, (int eventType, uint shipId, uint _genArg1, ulong _genArg2, ClientId client), eventType, shipId, _genArg1, _genArg2, client)
	SERVER_FUNCTION(
	    MineAsteroid, (uint systemId, Vector const& pos, uint crateId, uint lootId, uint count, ClientId client), systemId, pos, crateId, lootId, count, client)
	SERVER_FUNCTION(RequestCreateShip, (ClientId client), client)
	SERVER_FUNCTION(SPScanCargo, (uint const& _genArg1, uint const& _genArg2, uint _genArg3), _genArg1, _genArg2, _genArg3)
	SERVER_FUNCTION(SetManeuver, (ClientId client, XSetManeuver const& sm), client, sm)
	SERVER_FUNCTION(InterfaceItemUsed, (uint _genArg1, uint _genArg2), _genArg1, _genArg2)
	SERVER_FUNCTION(AbortMission, (ClientId client, uint _genArg1), client, _genArg1)
	SERVER_FUNCTION_AS(SetWeaponGroup, (ClientId client, uint _genArg1, int _genArg2),
	    Server.SetWeaponGroup(client, reinterpret_cast<uchar*>(_genArg1), _genArg2), client, _genArg1, _genArg2)
	SERVER_FUNCTION_AS(SetVisitedState, (ClientId client, uint objHash, int state), Server.SetVisitedState(client, reinterpret_cast<uchar*>(objHash), state),
	    client, objHash, state)
	SERVER_FUNCTION_AS(RequestBestPath, (ClientId client, BestPathInfo* bpi, int bestPathInfoStructSize),
	    Server.RequestBestPath(client, reinterpret_cast<uchar*>(bpi), bestPathInfoStructSize), client, bpi, bestPathInfoStructSize)
	SERVER_FUNCTION_AS(RequestPlayerStats, (ClientId client, uint _genArg1, int _genArg2),
	    Server.RequestPlayerStats(client, reinterpret_cast<uchar*>(_genArg1), _genArg2), client, _genArg1, _genArg2)
	SERVER_FUNCTION_AS(PopupDialog, (ClientId client, uint buttonClicked), Server.PopUpDialog(client, buttonClicked), client, buttonClicked)
	SERVER_FUNCTION_AS(RequestGroupPositions, (ClientId client, uint _genArg1, int _genArg2),
	    Server.RequestGroupPositions(client, reinterpret_cast<uchar*>(_genArg1), _genArg2), client, _genArg1, _genArg2)
	SERVER_FUNCTION_AS(SetInterfaceState, (ClientId client, uint _genArg1, int _genArg2),
	    Server.SetInterfaceState(client, reinterpret_cast<uchar*>(_genArg1), _genArg2), client, _genArg1, _genArg2)
	SERVER_FUNCTION_AS(RequestRankLevel, (ClientId client, uint _genArg1, int _genArg2),
	    Server.RequestRankLevel(client, reinterpret_cast<uchar*>(_genArg1), _genArg2), client, _genArg1, _genArg2)
	SERVER_FUNCTION(AcceptTrade, (ClientId client, bool _genArg1), client, _genArg1)
	SERVER_FUNCTION(SetTradeMoney, (ClientId client, ulong _genArg1), client, _genArg1)
	SERVER_FUNCTION(AddTradeEquip, (ClientId client, EquipDesc const& ed), client, ed)
	SERVER_FUNCTION(DelTradeEquip, (ClientId client, EquipDesc const& ed), client, ed)
	SERVER_FUNCTION(RequestTrade, (uint _genArg1, uint _genArg2), _genArg1, _genArg2)
	SERVER_FUNCTION(StopTradeRequest, (ClientId client), client)

	void __stdcall Dock([[maybe_unused]] uint const& _genArg1, [[maybe_unused]] uint const& _genArg2)
	{
	}
} // namespace IServerImplHook

HookEntry IServerImplEntries[] = {
    {FARPROC(IServerImplHook::SubmitChat), -0x008, nullptr},
    {FARPROC(IServerImplHook::FireWeapon), 0x000, nullptr},
    {FARPROC(IServerImplHook::ActivateEquip), 0x004, nullptr},
    {FARPROC(IServerImplHook::ActivateCruise), 0x008, nullptr},
    {FARPROC(IServerImplHook::ActivateThrusters), 0x00C, nullptr},
    {FARPROC(IServerImplHook::SetTarget), 0x010, nullptr},
    {FARPROC(IServerImplHook::TractorObjects), 0x014, nullptr},
    {FARPROC(IServerImplHook::GoTradelane), 0x018, nullptr},
    {FARPROC(IServerImplHook::StopTradelane), 0x01C, nullptr},
    {FARPROC(IServerImplHook::JettisonCargo), 0x020, nullptr},
    {FARPROC(IServerImplHook::DisConnect), 0x040, nullptr},
    {FARPROC(IServerImplHook::OnConnect), 0x044, nullptr},
    {FARPROC(IServerImplHook::Login), 0x048, nullptr},
    {FARPROC(IServerImplHook::CharacterInfoReq), 0x04C, nullptr},
    {FARPROC(IServerImplHook::CharacterSelect), 0x050, nullptr},
    {FARPROC(IServerImplHook::CreateNewCharacter), 0x058, nullptr},
    {FARPROC(IServerImplHook::DestroyCharacter), 0x05C, nullptr},
    {FARPROC(IServerImplHook::ReqShipArch), 0x064, nullptr},
    {FARPROC(IServerImplHook::ReqHullStatus), 0x068, nullptr},
    {FARPROC(IServerImplHook::ReqCollisionGroups), 0x06C, nullptr},
    {FARPROC(IServerImplHook::ReqEquipment), 0x070, nullptr},
    {FARPROC(IServerImplHook::ReqAddItem), 0x078, nullptr},
    {FARPROC(IServerImplHook::ReqRemoveItem), 0x07C, nullptr},
    {FARPROC(IServerImplHook::ReqModifyItem), 0x080, nullptr},
    {FARPROC(IServerImplHook::ReqSetCash), 0x084, nullptr},
    {FARPROC(IServerImplHook::ReqChangeCash), 0x088, nullptr},
    {FARPROC(IServerImplHook::BaseEnter), 0x08C, nullptr},
    {FARPROC(IServerImplHook::BaseExit), 0x090, nullptr},
    {FARPROC(IServerImplHook::LocationEnter), 0x094, nullptr},
    {FARPROC(IServerImplHook::LocationExit), 0x098, nullptr},
    {FARPROC(IServerImplHook::BaseInfoRequest), 0x09C, nullptr},
    {FARPROC(IServerImplHook::LocationInfoRequest), 0x0A0, nullptr},
    {FARPROC(IServerImplHook::GFObjSelect), 0x0A4, nullptr},
    {FARPROC(IServerImplHook::GFGoodVaporized), 0x0A8, nullptr},
    {FARPROC(IServerImplHook::MissionResponse), 0x0AC, nullptr},
    {FARPROC(IServerImplHook::TradeResponse), 0x0B0, nullptr},
    {FARPROC(IServerImplHook::GFGoodBuy), 0x0B4, nullptr},
    {FARPROC(IServerImplHook::GFGoodSell), 0x0B8, nullptr},
    {FARPROC(IServerImplHook::SystemSwitchOutComplete), 0x0BC, nullptr},
    {FARPROC(IServerImplHook::PlayerLaunch), 0x0C0, nullptr},
    {FARPROC(IServerImplHook::LaunchComplete), 0x0C4, nullptr},
    {FARPROC(IServerImplHook::JumpInComplete), 0x0C8, nullptr},
    {FARPROC(IServerImplHook::Hail), 0x0CC, nullptr},
    {FARPROC(IServerImplHook::SPObjUpdate), 0x0D0, nullptr},
    {FARPROC(IServerImplHook::SPMunitionCollision), 0x0D4, nullptr},
    {FARPROC(IServerImplHook::SPObjCollision), 0x0DC, nullptr},
    {FARPROC(IServerImplHook::SPRequestUseItem), 0x0E0, nullptr},
    {FARPROC(IServerImplHook::SPRequestInvincibility), 0x0E4, nullptr},
    {FARPROC(IServerImplHook::RequestEvent), 0x0F0, nullptr},
    {FARPROC(IServerImplHook::RequestCancel), 0x0F4, nullptr},
    {FARPROC(IServerImplHook::MineAsteroid), 0x0F8, nullptr},
    {FARPROC(IServerImplHook::RequestCreateShip), 0x100, nullptr},
    {FARPROC(IServerImplHook::SPScanCargo), 0x104, nullptr},
    {FARPROC(IServerImplHook::SetManeuver), 0x108, nullptr},
    {FARPROC(IServerImplHook::InterfaceItemUsed), 0x10C, nullptr},
    {FARPROC(IServerImplHook::AbortMission), 0x110, nullptr},
    {FARPROC(IServerImplHook::SetWeaponGroup), 0x118, nullptr},
    {FARPROC(IServerImplHook::SetVisitedState), 0x11C, nullptr},
    {FARPROC(IServerImplHook::RequestBestPath), 0x120, nullptr},
    {FARPROC(IServerImplHook::RequestPlayerStats), 0x124, nullptr},
    {FARPROC(IServerImplHook::PopupDialog), 0x128, nullptr},
    {FARPROC(IServerImplHook::RequestGroupPositions), 0x12C, nullptr},
    {FARPROC(IServerImplHook::SetInterfaceState), 0x134, nullptr},
    {FARPROC(IServerImplHook::RequestRankLevel), 0x138, nullptr},
    {FARPROC(IServerImplHook::InitiateTrade), 0x13C, nullptr},
    {FARPROC(IServerImplHook::TerminateTrade), 0x140, nullptr},
    {FARPROC(IServerImplHook::AcceptTrade), 0x144, nullptr},
    {FARPROC(IServerImplHook::SetTradeMoney), 0x148, nullptr},
    {FARPROC(IServerImplHook::AddTradeEquip), 0x14C, nullptr},
    {FARPROC(IServerImplHook::DelTradeEquip), 0x150, nullptr},
    {FARPROC(IServerImplHook::RequestTrade), 0x154, nullptr},
    {FARPROC(IServerImplHook::StopTradeRequest), 0x158, nullptr},
    {FARPROC(IServerImplHook::Dock), 0x16C, nullptr},
};
