#pragma once
#include "Global.hpp"
#include <FLHook/Hooks/PatchList.hpp>

/**
 * @brief The functions in this folder are called for what the game does inside of itself, for example when a ship is damaged. Those with __fastcall stand in
 * for a function that belongs to an object. The object is the first argument, and the second one has no meaning: it is only there because the game passes the
 * others on the stack. Where that isn't possible, because the game is in the middle of a function, there is one whose name starts with Naked. It takes the
 * arguments from where the game has them, and calls the function without it. Hooks/Install.cpp stores the functions of the game that were replaced in the
 * variables here.
 */
namespace IEngineHook
{
	/**
	 * @brief Finds the ship or solar for which the server has this.
	 * @param inspect The object of the server.
	 * @return The ship or solar.
	 */
	inline CSimple* GetObjectOf(const void* inspect)
	{
		return static_cast<CSimple* const*>(inspect)[4];
	}

	// CharacterFile.cpp
	extern FARPROC originalUpdateFile;

	/**
	 * @brief Replaces the function that saves a character. Remembers whose file it is for ReplaceCharacterFile, which the function calls.
	 * @param player The data of the player.
	 * @param filename The name of the file.
	 * @param saveTime The time of the game.
	 * @param unknown Not known, but the function of the game needs it.
	 * @return What the function of the game returns, which is 0 if it failed.
	 */
	int __fastcall UpdateFile(PlayerData* player, void*, char* filename, const wchar_t* saveTime, int unknown);

	/**
	 * @brief Opens the file into which the game writes a character, also if another program, for example a virus scanner, uses it at this moment.
	 * @param path The file.
	 * @param mode What the game wants to do with it, like for fopen.
	 * @return The file, or null if it can't be opened.
	 */
	FILE* __cdecl OpenNewCharacterFile(const char* path, const char* mode);

	/**
	 * @brief Adds the section [flhook] to the new file of a character, encrypted unless the settings say otherwise, and puts it in the place of the old one.
	 * The game would delete the old one first, and not notice if one of the two fails. The player would get back an old character then, or none.
	 * @param newFile What the game has written.
	 * @param characterFile The file of the character.
	 * @return 0, or -1 if the old file is still there.
	 */
	int __cdecl ReplaceCharacterFile(const char* newFile, const char* characterFile);

	// Damage.cpp
	extern FARPROC originalGuidedHit;
	extern FARPROC originalDamageHit;
	extern FARPROC originalDamageHit2;
	extern FARPROC originalNonGunWeaponHitsBase;

	/**
	 * @brief Replaces the function for hits by missiles, torpedoes and mines.
	 * @param inspect The object that is hit.
	 * @param missile The missile, torpedo or mine.
	 * @param damage The damage.
	 * @return 1 if the hit has no effect.
	 */
	int __fastcall GuidedHit(char* inspect, void*, char* missile, DamageList* damage);

	/**
	 * @brief Replaces the function that adds the damage of one part of a ship to a list. The game doesn't tell here which ship it is, so the functions that are
	 * called before this one store it in damagedClientId.
	 * @param damageList The list.
	 * @param subObjectId The part of the ship.
	 * @param hitPoints How much of the part is left.
	 * @param fate Whether the part is destroyed.
	 */
	void __fastcall AddDamageEntry(DamageList* damageList, void*, unsigned short subObjectId, float hitPoints, DamageEntry::SubObjFate fate);

	/**
	 * @brief Replaces the function that damages the hull of something.
	 * @param inspect The object that is hit.
	 * @param hitPoints How much damage it is.
	 * @param damage The list for the damage.
	 * @return What the function of the game returns.
	 */
	int __fastcall DamageHit(char* inspect, void*, uint hitPoints, DamageList* damage);

	/**
	 * @brief Replaces the function that damages a piece of equipment.
	 * @param inspect The object that is hit.
	 * @param equipment The piece of equipment.
	 * @param hitPoints How much damage it is.
	 * @param damage The list for the damage.
	 * @return What the function of the game returns.
	 */
	int __fastcall DamageHit2(char* inspect, void*, void* equipment, uint hitPoints, DamageList* damage);

	/**
	 * @brief Replaces the function for hits by missiles, torpedoes and mines on a base. AddDamageEntry needs to know how much was left before.
	 * @param inspect The object that is hit.
	 * @param missile The missile, torpedo or mine.
	 * @param damage The damage.
	 * @return What the function of the game returns.
	 */
	int __fastcall NonGunWeaponHitsBase(char* inspect, void*, char* missile, DamageList* damage);

	// Death.cpp
	extern FARPROC originalShipDestroyed;

	/**
	 * @brief Calls ShipDestroyed before the function of the game. The game gives this function only two arguments. The damage is what its caller has on the
	 * stack behind them. If the ship was not destroyed by damage, the plugins get an empty list.
	 */
	void NakedShipDestroyed();

	/**
	 * @brief Called when a base is destroyed.
	 * @param objectId The base as an object in space.
	 * @param clientBy The player who has destroyed it.
	 */
	void BaseDestroyed(uint objectId, ClientId clientBy);

	// Disconnect.cpp
	extern FARPROC originalDisconnectPacketSent;

	/** @brief Calls DisconnectPacketSent before the function of the game, and leaves that out if the player must not disappear yet. */
	void NakedDisconnectPacketSent();

	// Docking.cpp

	/**
	 * @brief Replaces the function that answers a ship that wants to dock, or that docks it.
	 * @param shipId The ship.
	 * @param spaceId The object with the docking port.
	 * @param dockPortIndex The number of the port, starting with 0. It is -1 if the ship can't dock.
	 * @param response What the ship gets to know.
	 * @return What the function of the game returns.
	 */
	int __cdecl DockCall(const uint& shipId, const uint& spaceId, int dockPortIndex, DOCK_HOST_RESPONSE response);

	/**
	 * @brief Replaces the function that finds where a ship starts when it leaves a base.
	 * @param obj The object with the docking port.
	 * @param position Receives the position.
	 * @param orientation Receives the rotation.
	 * @param dock The number of the port.
	 * @return What the function of the game returns.
	 */
	bool __fastcall LaunchPosition(CEqObj& obj, void*, Vector& position, Matrix& orientation, int dock);

	// SaveFolder.cpp

	/** @brief Finds the folder with the accounts, which can be chosen in dacom.ini. */
	void FindSaveFolder();

	/**
	 * @brief Replaces the function of the game that finds the folder with the accounts.
	 * @param path Receives the path.
	 * @return Always true.
	 */
	bool GetSaveFolder(char* path);

	// SendChat.cpp

	/**
	 * @brief Replaces the function that sends a chat message to a player. Uses the font that the player has chosen, and leaves out whom they ignore.
	 * @param client The player.
	 * @param clientTo The kind of chat, or the player for a private message.
	 * @param size The number of bytes.
	 * @param rdl The message.
	 */
	void __stdcall SendChat(ClientId client, ClientId clientTo, uint size, void* rdl);

	/**
	 * @brief Sends a text to a player without looking at it again.
	 * @param client The player.
	 * @param clientTo The kind of chat.
	 * @param size The number of bytes.
	 * @param rdl The message.
	 */
	void SendChatPacket(ClientId client, ClientId clientTo, uint size, const void* rdl);

	// SendComm.cpp
	extern FunctionDetour<decltype(&pub::SpaceObj::SendComm)> sendCommDetour;
	extern PatchList callsignPatches; // the callsign of the player who was called last

	/**
	 * @brief Replaces the function that sends a voice line. NPCs call players by the callsign that they have.
	 * @param fromShipId The ship that speaks.
	 * @param toShipId The ship that listens.
	 * @param voiceId The voice.
	 * @param costume The face.
	 * @param infocardId The number of the name.
	 * @param unknown1 The parts of the line.
	 * @param unknown2 The number of parts.
	 * @param infocardId2 The number of the second name.
	 * @param unknown3 How long it waits.
	 * @param unknown4 Not known, but the function of the game needs it.
	 * @return What the function of the game returns.
	 */
	int SendComm(uint fromShipId, uint toShipId, uint voiceId, const Costume* costume, uint infocardId, uint* unknown1, int unknown2, uint infocardId2,
	    float unknown3, bool unknown4);

	// Ship.cpp
	extern FARPROC originalInitCShip;
	extern FARPROC originalDestroyCShip;

	/**
	 * @brief Replaces the function that creates a ship.
	 * @param ship The ship.
	 * @param parameters What the ship is made of.
	 * @return What the function of the game returns.
	 */
	int __fastcall InitCShip(CShip* ship, void*, const void* parameters);

	/**
	 * @brief Replaces the function that removes a ship.
	 * @param ship The ship.
	 * @param flags Whether its memory is freed too.
	 * @return What the function of the game returns.
	 */
	void* __fastcall DestroyCShip(CShip* ship, void*, uint flags);

	// Time.cpp

	/**
	 * @brief Replaces the function that moves the clock of the game.
	 * @param interval The seconds since the last time.
	 */
	void __cdecl UpdateTime(double interval);

	/**
	 * @brief Replaces the function that lets the server do its work.
	 * @param interval The seconds since the last time.
	 */
	void __stdcall ElapseTime(float interval);
} // namespace IEngineHook
