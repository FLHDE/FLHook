#pragma once
#include "Global.hpp"
#include <Tools/Detour.hpp>

/* The functions in this folder are called for what the game does inside of itself, for example when a ship is damaged.
 *
 * The game calls those with Naked__ in the name. They take the arguments from where the game has put them, and call the function without it.
 * Hooks/Install.cpp stores the functions of the game that were replaced in the variables here. */
namespace IEngineHook
{
	// CharacterFile.cpp
	extern FARPROC g_OldUpdateFile;
	void Naked__UpdateFile();

	// Damage.cpp
	extern FARPROC g_OldGuidedHit;
	extern FARPROC g_OldDamageHit;
	extern FARPROC g_OldDamageHit2;
	extern FARPROC g_OldNonGunWeaponHitsBase;
	void Naked__GuidedHit();
	void Naked__AddDamageEntry();
	void Naked__DamageHit();
	void Naked__DamageHit2();
	void Naked__NonGunWeaponHitsBase();

	// Death.cpp
	extern FARPROC g_OldShipDestroyed;
	void Naked__ShipDestroyed();
	void BaseDestroyed(uint objectId, ClientId clientBy);

	// Disconnect.cpp
	extern FARPROC g_OldDisconnectPacketSent;
	void Naked__DisconnectPacketSent();

	// Engine.cpp
	extern FARPROC g_OldInitCShip;
	extern FARPROC g_OldDestroyCShip;
	extern FARPROC g_OldLaunchPosition;
	extern FARPROC g_OldLoadReputationFromCharacterFile;
	void Naked__CShip__Init();
	void Naked__CShip__Destroy();
	void Naked__LaunchPosition();
	void Naked__LoadReputationFromCharacterFile();
	void __cdecl UpdateTime(double interval);
	void __stdcall ElapseTime(float interval);
	int __cdecl DockCall(const uint& shipId, const uint& spaceId, int dockPortIndex, DOCK_HOST_RESPONSE response);
	int __cdecl FreeReputationVibe(int const& p1);

	// SaveFolder.cpp
	void FindSaveFolder();
	bool GetSaveFolder(char* path);

	// SendChat.cpp
	void __stdcall SendChat(ClientId client, ClientId clientTo, uint size, void* rdl);

	// SendComm.cpp
	extern FunctionDetour<decltype(&pub::SpaceObj::SendComm)> sendCommDetour;
	int SendComm(uint fromShipId, uint toShipId, uint voiceId, const Costume* costume, uint infocardId, uint* a5, int a6, uint infocardId2, float a8, bool a9);
} // namespace IEngineHook
