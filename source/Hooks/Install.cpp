#include "Hooks/Install.hpp"
#include <FLHook/Hooks/PatchList.hpp>
#include "Diagnostics/Exceptions.hpp"
#include "Diagnostics/HashLog.hpp"
#include "Fixes/ReplacedFunctions.hpp"
#include "Hooks/Engine/Engine.hpp"
#include "Hooks/Interface.hpp"

/* All that FLHook changes in the code of the game, until it is unloaded. The numbers are the distances from the start of the DLL.
 *
 * Only three things are not here, because they do not stay: StartupCache while the server starts, Hk::Admin::ChangeNPCSpawn while its load is too high, and
 * SendComm for the callsign of a player. */

using namespace IEngineHook;

static PatchList patches;
static PatchList settingPatches;

/** @brief Installs the hooks that are needed before the server starts. */
void InstallHooksWhenLoaded()
{
	// GetUserDataPath returns the SavePath of dacom.ini, if there is one
	FindSaveFolder();
	patches.Jump(reinterpret_cast<void*>(&GetUserDataPath), GetSaveFolder);

	patches.ReplacePointer(FLSERVER_ADDR(0x1BAB4), IServerImplHook::Update);
	patches.ReplacePointer(FLSERVER_ADDR(0x1BAB8), IServerImplHook::Shutdown);
	patches.ReplacePointer(FLSERVER_ADDR(0x1BABC), IServerImplHook::Startup);
}

/** @brief Installs the hooks that are needed while the server starts. */
void InstallHooksBeforeStartup()
{
#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
	// Write a dump if the server crashes. Newer versions of the C++ runtime would replace the filter after a buffer overrun.
	SetUnhandledExceptionFilter(WriteDumpOfCrash);
	patches.Jump(GetProcAddress(GetModuleHandle("kernel32.dll"), "SetUnhandledExceptionFilter"), KeepExceptionFilter);
#endif

	if (HashLog::Open())
		patches.Detour(HashLog::createIdDetour, HashLog::CreateIdAndLog);

	// What the server sends to a client: the object Client gets the table of functions of FLHook
	fakeClient = new IClientImpl;
	hookClient = &Client;
	patches.ReplacePointer(&Client, *reinterpret_cast<void**>(fakeClient), &oldClient);

	// Save the [flhook] section of character files
	patches.ReplaceCall(SRV_ADDR(0x6C547), UpdateFile, &originalUpdateFile);
	patches.ReplaceCall(SRV_ADDR(0x6C9CD), UpdateFile);
	// They are saved, even if another program uses the file for a moment. The game does not delete the old file before (_unlink) anymore.
	for (const DWORD call : {0x6CF80, 0x6E112})
		patches.CallInsteadOfPointer(SRV_ADDR(call), OpenNewCharacterFile);
	patches.Write(SRV_ADDR(0x6E16D), {0x90, 0x90, 0x90, 0x90, 0x90, 0x90});
	patches.CallInsteadOfPointer(SRV_ADDR(0x6E183), ReplaceCharacterFile);

	// Room for as many players as possible, and one more to allow renames: mov ecx, MAX_CLIENT_ID + 1. How many can join is set after the start.
	patches.Write(SRV_ADDR(0x64BC3), {0xB9, MAX_CLIENT_ID + 1, 0, 0, 0, 0x90});
}

/** @brief Changes the functions of the game that crash. */
static void PreventCrashes()
{
	patches.ReplacePointer(SRV_ADDR(0x84018), Fixes::FindRoot);

	patches.ReplaceCall(CONTENT_ADDR(0xC608D), Fixes::CallC4800, &Fixes::originalC4800);

	// The server crashes if something has the wrong destructible archetype (for example Newark is fuchu_core with hit_pts = 0), and a player starts from the
	// nearest base with this archetype (Manhattan). It also happens if several players die in the death zone of a planet, or if stations in a zone do not have
	// the same reputation as on the client.
	patches.Write(CONTENT_ADDR(0xC457F), {0x74, 0x11, 0xEB, 0x05});

	// This has to do with NPCs and what they say. What is missing there is where they come from, where they go to and their cargo.
	patches.Write(CONTENT_ADDR(0x47BC2), {0x90});
	patches.Call(CONTENT_ADDR(0x47BC3), Fixes::NakedCheckFormation);

	patches.ReplacePointer(CONTENT_ADDR(0x11C970), Fixes::CallEB330, &Fixes::originalEB330);
	patches.ReplacePointer(CONTENT_ADDR(0x11CA00), Fixes::CallEB330);

	patches.ReplaceCall(CONTENT_ADDR(0x5ED4B), Fixes::CallD8DD0, &Fixes::originalD8DD0);
	patches.ReplaceCall(CONTENT_ADDR(0xBD96A), Fixes::CallD8DD0);

	patches.ReplaceCall(CONTENT_ADDR(0xBDC80), Fixes::CallC71A0, &Fixes::originalC71A0);
	for (const DWORD call : {0xBDCF9, 0xBE41C, 0xC67E2, 0xC6AA5, 0xC6BE8, 0xC6F71, 0xC702A, 0xC713B, 0xC7180})
		patches.ReplaceCall(CONTENT_ADDR(call), Fixes::CallC71A0);

	const HMODULE engine = GetModuleHandle("engbase.dll");
	patches.Call(ModuleAddress(engine, 0x124BD), Fixes::NakedCall124BD);
	patches.Write(ModuleAddress(engine, 0x11A6D), {0x90});
	patches.Jump(ModuleAddress(engine, 0x11A6E), Fixes::NakedJump11A6D);

	// The name and the description of a character in the list that a player gets
	Fixes::leaveCharacterList = RC_ADDR(0x12638);
	patches.Call(RC_ADDR(0x11C84), Fixes::NakedCheckSpaceForText);
	patches.Call(RC_ADDR(0x11D0C), Fixes::NakedCheckSpaceForText);
	patches.Write(RC_ADDR(0x11D11), {0x90, 0x90, 0x90, 0x90});

	// Skip factions in a character file that do not exist or are there twice. There is space for a jump in front of the function that adds one.
	patches.Write(SRV_ADDR(0x679C6), {0x6F});
	patches.Jump(SRV_ADDR(0x78B39), Fixes::NakedLoadReputationFromCharacterFile);
	Fixes::originalLoadReputationFromCharacterFile = reinterpret_cast<FARPROC>(SRV_ADDR(0x78B40));

	// A ship that should land can be gone before the game gets to it, for example because the player has left. The server would crash.
	// je (the next one); sub edi, 8
	patches.Write(SRV_ADDR(0x2C1F5), {0x0F, 0x84, 0x44, 0x01, 0x00, 0x00, 0x83, 0xEF, 0x08});
}

/** @brief Changes the functions of the game that make mistakes. Those that don't replace a function are in the folder Fixes, where the hooks call them. */
static void CorrectMistakes()
{
	patches.ReplacePointer(FLSERVER_ADDR(0x1B0A0), Fixes::GetSeconds);

	// Free the whole list of reputations, or the server loses memory
	patches.ReplacePointer(SRV_ADDR(0x848E0), Fixes::FreeReputationVibe);
	patches.Write(SRV_ADDR(0x7F3F0), {0x90, 0x90, 0x90, 0x90, 0x90});

	// Fix the refire bug
	patches.Write(SRV_ADDR(0x2C057),
	    {0x75, 0x0B, 0xC7, 0x84, 0x8C, 0x9C, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x41, 0x83, 0xC2, 0x04, 0x39, 0xC1, 0x7C, 0xE9, 0xEB});

	// Announce ships that undock at any distance
	patches.Write(SRV_ADDR(0x173DA), {0xEB});
}

/** @brief Installs all other hooks. */
void InstallHooksBeforeFirstUpdate()
{
	// What the server gets from a client: the table of functions of the object Server
	auto* serverTable = *reinterpret_cast<char**>(&Server);
	for (const auto& [function, offset] : IServerImplHook::functions)
		patches.ReplacePointer(serverTable + offset, function);

	// Time
	patches.ReplacePointer(FLSERVER_ADDR(0x1B094), UpdateTime);
	patches.ReplacePointer(FLSERVER_ADDR(0x1BAB0), ElapseTime);

	// Ships
	patches.ReplacePointer(COMMON_ADDR(0x13C138), InitCShip, &originalInitCShip);
	patches.ReplacePointer(COMMON_ADDR(0x13C064), DestroyCShip, &originalDestroyCShip);
	patches.ReplacePointer(SRV_ADDR(0x87274), NakedShipDestroyed, &originalShipDestroyed);

	// Damage. Three kinds of objects each have a table with these functions.
	patches.ReplacePointer(SRV_ADDR(0x841EC), AddDamageEntry);
	patches.ReplacePointer(SRV_ADDR(0x87320), GuidedHit, &originalGuidedHit);
	patches.ReplacePointer(SRV_ADDR(0x85448), GuidedHit);
	patches.ReplacePointer(SRV_ADDR(0x87670), GuidedHit);
	patches.ReplacePointer(SRV_ADDR(0x853F4), DamageHit, &originalDamageHit);
	patches.ReplacePointer(SRV_ADDR(0x872CC), DamageHit);
	patches.ReplacePointer(SRV_ADDR(0x8761C), DamageHit);
	patches.ReplacePointer(SRV_ADDR(0x85458), DamageHit2, &originalDamageHit2);
	patches.ReplacePointer(SRV_ADDR(0x87330), DamageHit2);
	patches.ReplacePointer(SRV_ADDR(0x87680), DamageHit2);
	patches.ReplacePointer(SRV_ADDR(0x87668), NonGunWeaponHitsBase, &originalNonGunWeaponHitsBase);

	// Docking
	patches.ReplacePointer(CONTENT_ADDR(0x11358C), DockCall);
	patches.ReplacePointer(SRV_ADDR(0x8420C), LaunchPosition);

	// Messages and connections
	patches.ReplacePointer(RC_ADDR(0x3BB80), SendChat, &RCSendChatMsg);
	patches.Detour(sendCommDetour, SendComm);
	patches.ReplacePointer(DALIB_ADDR(0x4BEC), NakedDisconnectPacketSent, &originalDisconnectPacketSent);

	// The game only lets accounts with a special right write to everyone. SubmitChat decides that now.
	patches.Write(SRV_ADDR(0x399AB), {0xEB});

	PreventCrashes();
	CorrectMistakes();
	WriteSettingsToGame();
}

/** @brief Writes those settings to the game that are values in its code. */
void WriteSettingsToGame()
{
	const auto* config = FLHookConfig::GetConst();
	settingPatches.Undo();

	// These are also written if they are off, because some versions of Server.dll were changed for one of them.
	// "A player has died: ..." of the game, instead of the messages of FLHook
	settingPatches.Write(SRV_ADDR(0x39124), {config->messages.dieMsg ? byte(0xEB) : byte(0x74)});

	const std::vector<byte> encrypt = {0xE4, 0xB4};
	const std::vector<byte> doNotEncrypt = {0x14, 0xB3};
	for (const DWORD address : {0x6E10D, 0x6BFA6})
		settingPatches.Write(SRV_ADDR(address), config->general.disableCharfileEncryption ? doNotEncrypt : encrypt);

	for (const DWORD address : {0x3A068, 0x3A46E})
		settingPatches.Write(SRV_ADDR(address), {config->general.maxGroupSize ? static_cast<byte>(config->general.maxGroupSize) : byte(8)});

	// The distances of NPCs. For their visibility, the server compares the square.
	const auto& npcs = config->npcs;
	if (npcs.visibilityDistance > 0)
		settingPatches.WriteValue(SRV_ADDR(0x86AEC), npcs.visibilityDistance * npcs.visibilityDistance);
	if (npcs.persistDistance > 0)
		settingPatches.WriteValue(CONTENT_ADDR(0xD3D6E), npcs.persistDistance);
	if (npcs.spawnDistance > 0)
		settingPatches.WriteValue(CONTENT_ADDR(0x58F46), npcs.spawnDistance);
}

/** @brief Removes all hooks. */
void RemoveHooks()
{
	Hk::Admin::ChangeNPCSpawn(false);
	callsignPatches.Undo();
	settingPatches.Undo();
	patches.Undo();
#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
	SetUnhandledExceptionFilter(nullptr);
#endif
}
