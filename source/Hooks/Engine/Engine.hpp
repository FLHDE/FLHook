#pragma once
#include "Global.hpp"

/* The functions in this folder are called for what the game does inside of itself, for example when a ship is damaged.
 *
 * Those with __fastcall stand in for a function that belongs to an object. The object is the first argument, and the second one has no meaning: it is only
 * there because the game passes the others on the stack. Where that isn't possible, because the game is in the middle of a function, there is one with Naked__
 * in the name. It takes the arguments from where the game has them, and calls the function without it.
 *
 * Hooks/Install.cpp stores the functions of the game that were replaced in the variables here. */
namespace IEngineHook
{
	//! The ship or solar for which the server has this
	inline CSimple* GetObjectOf(const void* inspect)
	{
		return static_cast<CSimple* const*>(inspect)[4];
	}

	// CharacterFile.cpp
	extern FARPROC g_OldUpdateFile;
	int __fastcall UpdateFile(PlayerData* player, void*, char* filename, const wchar_t* savetime, int b);

	// Damage.cpp
	extern FARPROC g_OldGuidedHit;
	extern FARPROC g_OldDamageHit;
	extern FARPROC g_OldDamageHit2;
	extern FARPROC g_OldNonGunWeaponHitsBase;
	int __fastcall GuidedHit(char* inspect, void*, char* missile, DamageList* damage);
	void __fastcall AddDamageEntry(DamageList* dmgList, void*, unsigned short subObjId, float hitPts, DamageEntry::SubObjFate fate);
	int __fastcall DamageHit(char* inspect, void*, uint hitPoints, DamageList* damage);
	int __fastcall DamageHit2(char* inspect, void*, void* equipment, uint hitPoints, DamageList* damage);
	int __fastcall NonGunWeaponHitsBase(char* inspect, void*, char* missile, DamageList* damage);

	// Death.cpp
	extern FARPROC g_OldShipDestroyed;
	void Naked__ShipDestroyed();
	void BaseDestroyed(uint objectId, ClientId clientBy);

	// Disconnect.cpp
	extern FARPROC g_OldDisconnectPacketSent;
	void Naked__DisconnectPacketSent();

	// Docking.cpp
	int __cdecl DockCall(const uint& shipId, const uint& spaceId, int dockPortIndex, DOCK_HOST_RESPONSE response);
	bool __fastcall LaunchPosition(CEqObj& obj, void*, Vector& position, Matrix& orientation, int dock);

	// Reputation.cpp
	extern FARPROC g_OldLoadReputationFromCharacterFile;
	int __cdecl FreeReputationVibe(int const& p1);
	void Naked__LoadReputationFromCharacterFile();

	// SaveFolder.cpp
	void FindSaveFolder();
	bool GetSaveFolder(char* path);

	// SendChat.cpp
	void __stdcall SendChat(ClientId client, ClientId clientTo, uint size, void* rdl);
	//! Sends a text to a player without looking at it again
	void SendChatPacket(ClientId client, ClientId clientTo, uint size, const void* rdl);

	// SendComm.cpp
	extern FunctionDetour<decltype(&pub::SpaceObj::SendComm)> sendCommDetour;
	int SendComm(uint fromShipId, uint toShipId, uint voiceId, const Costume* costume, uint infocardId, uint* a5, int a6, uint infocardId2, float a8, bool a9);

	// Ship.cpp
	extern FARPROC g_OldInitCShip;
	extern FARPROC g_OldDestroyCShip;
	int __fastcall CShip__Init(CShip* ship, void*, const void* parameters);
	void* __fastcall CShip__Destroy(CShip* ship, void*, uint flags);

	// Time.cpp
	void __cdecl UpdateTime(double interval);
	void __stdcall ElapseTime(float interval);
} // namespace IEngineHook
