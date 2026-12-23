#pragma once

// What FLHook keeps about the server while it runs, and where the parts of the game are in memory

struct DLL CoreGlobals : Singleton<CoreGlobals>
{
	uint damageToClientId = 0;

	bool messageSystem = false;
	bool messageUniverse = false;

	std::string accPath;

	uint serverLoadInMs = 0;
	uint playerCount = 0;
	bool disableNpcs = false;

	std::list<BaseInfo> allBases;

	bool flhookReady = false;
};

//! What FLHook keeps about each player
extern DLL std::array<CLIENT_INFO, MaxClientId + 1> ClientInfo;

namespace IServerImplHook
{
	struct SubmitData
	{
		bool inSubmitChat = false;
		std::wstring characterName;
	};
	const DLL extern std::unique_ptr<SubmitData> chatData;
} // namespace IServerImplHook

DLL extern bool g_NonGunHitsBase;
DLL extern float g_LastHitPts;

// The server and its DLLs
extern DLL HANDLE hProcFL;
extern DLL HMODULE hModServer;
extern DLL HMODULE hModCommon;
extern DLL HMODULE hModRemoteClient;
extern DLL HMODULE hModDPNet;
extern DLL HMODULE hModDaLib;
extern DLL HMODULE hModContent;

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
