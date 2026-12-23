#include "Global.hpp"

namespace IEngineHook
{
	void __cdecl UpdateTime(double interval);
	void __stdcall ElapseTime(float interval);
	int __cdecl DockCall(const uint& shipId, const uint& spaceId, int flags, DOCK_HOST_RESPONSE response);
	int __cdecl FreeReputationVibe(int const& p1);

	void Naked__CShip__Init();
	void Naked__CShip__Destroy();
	void Naked__LaunchPosition();
	void Naked__LoadReputationFromCharacterFile();

	extern FARPROC g_OldInitCShip;
	extern FARPROC g_OldDestroyCShip;
	extern FARPROC g_OldLaunchPosition;
	extern FARPROC g_OldLoadReputationFromCharacterFile;
} // namespace IEngine

void __stdcall ShipDestroyed(DamageList* dmgList, DWORD* ecx, uint kill);
void __stdcall NonGunWeaponHitsBaseBefore(char* ECX, char* p1, DamageList* dmg);
void __stdcall SendChat(ClientId client, ClientId clientTo, uint size, void* rdl);

extern FARPROC g_OldShipDestroyed;
extern FARPROC g_OldNonGunWeaponHitsBase;
extern FARPROC g_OldDamageHit, g_OldDamageHit2;
extern FARPROC g_OldDisconnectPacketSent;
extern FARPROC g_OldGuidedHit;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

PatchInfo piFLServerEXE = {"flserver.exe",
    0x0400000,
    {
        {0x041B094, &IEngineHook::UpdateTime, 4, nullptr, false},
        {0x041BAB0, &IEngineHook::ElapseTime, 4, nullptr, false},

        {0, nullptr, 0, nullptr} // terminate
    }};

PatchInfo piContentDLL = {"content.dll",
    0x6EA0000,
    {
        {0x6FB358C, &IEngineHook::DockCall, 4, nullptr, false},

        {0, nullptr, 0, nullptr} // terminate
    }};

PatchInfo piCommonDLL = {"common.dll",
    0x6260000,
    {

        {0x0639C138, &IEngineHook::Naked__CShip__Init, 4, &IEngineHook::g_OldInitCShip, false},
        {0x0639C064, &IEngineHook::Naked__CShip__Destroy, 4, &IEngineHook::g_OldDestroyCShip, false},

        {0, nullptr, 0, nullptr} // terminate
    }};

PatchInfo piServerDLL = {"server.dll",
    0x6CE0000,
    {
        {0x6D67274, &Naked__ShipDestroyed, 4, &g_OldShipDestroyed, false},
        {0x6D641EC, &Naked__AddDamageEntry, 4, nullptr, false},
        {0x6D67320, &Naked__GuidedHit, 4, &g_OldGuidedHit, false},
        {0x6D65448, &Naked__GuidedHit, 4, nullptr, false},
        {0x6D67670, &Naked__GuidedHit, 4, nullptr, false},
        {0x6D653F4, &Naked__DamageHit, 4, &g_OldDamageHit, false},
        {0x6D672CC, &Naked__DamageHit, 4, nullptr, false},
        {0x6D6761C, &Naked__DamageHit, 4, nullptr, false},
        {0x6D65458, &Naked__DamageHit2, 4, &g_OldDamageHit2, false},
        {0x6D67330, &Naked__DamageHit2, 4, nullptr, false},
        {0x6D67680, &Naked__DamageHit2, 4, nullptr, false},
        {0x6D67668, &Naked__NonGunWeaponHitsBase, 4, &g_OldNonGunWeaponHitsBase, false},
        {0x6D6420C, &IEngineHook::Naked__LaunchPosition, 4, &IEngineHook::g_OldLaunchPosition, false},
        {0x6D648E0, &IEngineHook::FreeReputationVibe, 4, nullptr, false},

        {0, nullptr, 0, nullptr} // terminate
    }};

PatchInfo piRemoteClientDLL = {"remoteclient.dll",
    0x6B30000,
    {
        {0x6B6BB80, &SendChat, 4, &RCSendChatMsg, false},

        {0, nullptr, 0, nullptr} // terminate
    }};

PatchInfo piDaLibDLL = {"dalib.dll",
    0x65C0000,
    {
        {0x65C4BEC, &Naked__DisconnectPacketSent, 4, &g_OldDisconnectPacketSent, false},

        {0, nullptr, 0, nullptr} // terminate
    }};

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Patch(PatchInfo& pi)
{
	HMODULE hMod = GetModuleHandle(pi.szBinName);
	if (!hMod)
		return false;

	for (uint i = 0; (i < sizeof(pi.piEntries) / sizeof(PatchInfoEntry)); i++)
	{
		if (!pi.piEntries[i].pAddress)
			break;

		char* pAddress = ModuleAddress(hMod, pi.piEntries[i].pAddress - pi.pBaseAddress);
		if (!pi.piEntries[i].pOldValue)
		{
			pi.piEntries[i].pOldValue = new char[pi.piEntries[i].iSize];
			pi.piEntries[i].bAlloced = true;
		}
		else
			pi.piEntries[i].bAlloced = false;

		ReadProcMem(pAddress, pi.piEntries[i].pOldValue, pi.piEntries[i].iSize);
		WriteProcMem(pAddress, &pi.piEntries[i].pNewValue, pi.piEntries[i].iSize);
	}

	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool RestorePatch(PatchInfo& pi)
{
	HMODULE hMod = GetModuleHandle(pi.szBinName);
	if (!hMod)
		return false;

	for (uint i = 0; (i < sizeof(pi.piEntries) / sizeof(PatchInfoEntry)); i++)
	{
		if (!pi.piEntries[i].pAddress)
			break;

		char* pAddress = ModuleAddress(hMod, pi.piEntries[i].pAddress - pi.pBaseAddress);
		WriteProcMem(pAddress, pi.piEntries[i].pOldValue, pi.piEntries[i].iSize);
		if (pi.piEntries[i].bAlloced)
			delete[] pi.piEntries[i].pOldValue;
	}

	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

char szRepFreeFixOld[5];

/**************************************************************************************************************
install the callback hooks
**************************************************************************************************************/

void InitHookExports()
{
	// install IServerImpl callbacks in remoteclient.dll
	auto* pServer = reinterpret_cast<char*>(&Server);
	memcpy(&pServer, pServer, 4);
	for (auto& entry : IServerImplEntries)
	{
		char* pAddress = pServer + entry.dwRemoteAddress;
		ReadProcMem(pAddress, &entry.fpOldProc, 4);
		WriteProcMem(pAddress, &entry.fpProc, 4);
	}

	// patch it
	Patch(piFLServerEXE);
	Patch(piContentDLL);
	Patch(piCommonDLL);
	Patch(piServerDLL);
	Patch(piRemoteClientDLL);
	Patch(piDaLibDLL);

	DetourSendComm();

	// patch rep array free
	char szNOPs[] = { '\x90', '\x90', '\x90', '\x90', '\x90' };
	char* pAddress = SRV_ADDR(ADDR_SRV_REPARRAYFREE);
	ReadProcMem(pAddress, szRepFreeFixOld, 5);
	WriteProcMem(pAddress, szNOPs, 5);

	// patch flserver so it can better handle faulty house entries in char files

	// divert call to house load/save func
	pAddress = SRV_ADDR(0x679C6);
	char szDivertJump[] = { '\x6F' };

	WriteProcMem(pAddress, szDivertJump, 1);

	// install hook at new address
	pAddress = SRV_ADDR(0x78B39);

	char szMovEAX[] = { '\xB8' };
	char szJMPEAX[] = { '\xFF', '\xE0' };

	const auto fpLoadRepFromCharFile = &IEngineHook::Naked__LoadReputationFromCharacterFile;

	WriteProcMem(pAddress, szMovEAX, 1);
	WriteProcMem(pAddress + 1, &fpLoadRepFromCharFile, 4);
	WriteProcMem(pAddress + 5, szJMPEAX, 2);

	IEngineHook::g_OldLoadReputationFromCharacterFile = reinterpret_cast<FARPROC>(SRV_ADDR(0x78B40));

	// some setting relate hooks
	HookRehashed();

	// Fix Refire bug
	std::array<byte, 22> refireBytes = {0x75, 0x0B, 0xC7, 0x84, 0x8C, 0x9C, 00, 00, 00, 00, 00, 00, 00, 0x41, 0x83, 0xC2, 0x04, 0x39, 0xC1, 0x7C, 0xE9, 0xEB };
	WriteProcMem(SRV_ADDR(0x02C057), refireBytes.data(), 22);

	// Enable undocking announcer regardless of distance
	std::array<byte, 1> undockAnnouncerBytes = {0xEB};
	WriteProcMem(SRV_ADDR(0x173da), undockAnnouncerBytes.data(), 1);
}

void PatchClientImpl()
{
	// install IClientImpl callback
	FakeClient = new IClientImpl;
	HookClient = &Client;

	memcpy(&OldClient, &Client, 4);
	WriteProcMem(&Client, FakeClient, 4);
}

/**************************************************************************************************************
uninstall the callback hooks
**************************************************************************************************************/

void UnloadHookExports()
{
	char* pAddress = nullptr;

	// uninstall IServerImpl callbacks in remoteclient.dll
	auto* pServer = reinterpret_cast<char*>(&Server);
	memcpy(&pServer, pServer, 4);
	for (const auto& entry : IServerImplEntries)
		WriteProcMem(pServer + entry.dwRemoteAddress, &entry.fpOldProc, 4);

	// reset npc spawn setting
	Hk::Admin::ChangeNPCSpawn(false);

	// restore other hooks
	RestorePatch(piFLServerEXE);
	RestorePatch(piContentDLL);
	RestorePatch(piCommonDLL);
	RestorePatch(piServerDLL);
	RestorePatch(piRemoteClientDLL);
	RestorePatch(piDaLibDLL);

	UnDetourSendComm();

	// unpatch rep array free
	pAddress = SRV_ADDR(ADDR_SRV_REPARRAYFREE);
	WriteProcMem(pAddress, szRepFreeFixOld, 5);

	// unpatch flserver so it can better handle faulty house entries in char
	// files

	// undivert call to house load/save func
	pAddress = SRV_ADDR(0x679C6);
	char szDivertJump[] = { '\x76' };
	WriteProcMem(pAddress, szDivertJump, 1);

	// anti-death-msg
	char szOld[] = { '\x74' };
	pAddress = SRV_ADDR(ADDR_ANTIdIEMSG);
	WriteProcMem(pAddress, szOld, 1);

	// plugins
	PluginManager::i()->unloadAll();

	// Undo refire bug
	std::array<byte, 22> refireBytes = {0x74, 0x0A, 0x41, 0x83, 0xC2, 0x04, 0x3B, 0xC8, 0x7C, 0xF4, 0xEB, 0x0B, 0xC7, 0x84, 0x8C, 0x9C, 0, 0, 0, 0, 0, 0};
	WriteProcMem(SRV_ADDR(0x02C057), refireBytes.data(), 22);

	// undocking announcer regardless of distance
	std::array<byte, 1> undockAnnouncerBytes = {0x74};
	WriteProcMem(SRV_ADDR(0x173da), undockAnnouncerBytes.data(), 1);
}

/**************************************************************************************************************
settings were rehashed
sometimes adjustments need to be made after a rehash
**************************************************************************************************************/

void HookRehashed()
{
	char* pAddress = nullptr;

	// anti-deathmsg
	if (FLHookConfig::i()->messages.dieMsg)
	{ // disables the "old" "A Player has died: ..." messages
		char szJMP[] = { '\xEB' };
		pAddress = SRV_ADDR(ADDR_ANTIdIEMSG);
		WriteProcMem(pAddress, szJMP, 1);
	}
	else
	{
		char szOld[] = { '\x74' };
		pAddress = SRV_ADDR(ADDR_ANTIdIEMSG);
		WriteProcMem(pAddress, szOld, 1);
	}

	// charfile encyption(doesn't get disabled when unloading FLHook)
	if (FLHookConfig::i()->general.disableCharfileEncryption)
	{
		char szBuf[] = { '\x14', '\xB3' };
		pAddress = SRV_ADDR(ADDR_DISCFENCR);
		WriteProcMem(pAddress, szBuf, 2);
		pAddress = SRV_ADDR(ADDR_DISCFENCR2);
		WriteProcMem(pAddress, szBuf, 2);
	}
	else
	{
		char szBuf[] = { '\xE4', '\xB4' };
		pAddress = SRV_ADDR(ADDR_DISCFENCR);
		WriteProcMem(pAddress, szBuf, 2);
		pAddress = SRV_ADDR(ADDR_DISCFENCR2);
		WriteProcMem(pAddress, szBuf, 2);
	}

	// maximum group size
	if (FLHookConfig::i()->general.maxGroupSize > 0)
	{
		char cNewGroupSize = FLHookConfig::i()->general.maxGroupSize & 0xFF;
		pAddress = SRV_ADDR(ADDR_SRV_MAXGROUPSIZE);
		WriteProcMem(pAddress, &cNewGroupSize, 1);
		pAddress = SRV_ADDR(ADDR_SRV_MAXGROUPSIZE2);
		WriteProcMem(pAddress, &cNewGroupSize, 1);
	}
	else
	{ // default
		char cNewGroupSize = 8;
		pAddress = SRV_ADDR(ADDR_SRV_MAXGROUPSIZE);
		WriteProcMem(pAddress, &cNewGroupSize, 1);
		pAddress = SRV_ADDR(ADDR_SRV_MAXGROUPSIZE2);
		WriteProcMem(pAddress, &cNewGroupSize, 1);
	}
}
