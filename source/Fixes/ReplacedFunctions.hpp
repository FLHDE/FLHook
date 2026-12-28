#pragma once
#include "Global.hpp"

/**
 * @brief The functions here replace some of the game that crash or do something wrong. Hooks/Install.cpp puts them into the code of the game, and stores what
 * was there before in the variables here. Nobody knows the names of most of these functions, so they are called after their address.
 */
namespace Fixes
{
	// ContentCrashes.cpp. A function that belongs to an object gets it in the register ecx. Only __fastcall can do the same outside of a class. Its second
	// argument is the register edx, which has nothing of interest.

	/**
	 * @brief Stops a crash at 0xEB4B5 in content.dll.
	 * @param object The object.
	 * @param argument Goes to the function of the game as it is.
	 * @return What the function returns, or 0 after a crash.
	 */
	char __fastcall CallEB330(void* object, void*, int argument);
	extern decltype(&CallEB330) originalEB330;

	/**
	 * @brief Stops a crash at 0xD8E14 in content.dll.
	 * @param object The object.
	 * @param argument1 Goes to the function of the game as it is.
	 * @param argument2 The same.
	 */
	void __fastcall CallD8DD0(void* object, void*, int argument1, int argument2);
	extern decltype(&CallD8DD0) originalD8DD0;

	/**
	 * @brief Stops a crash at 0xC71AE in content.dll.
	 * @param argument Goes to the function of the game as it is.
	 */
	void __cdecl CallC71A0(int argument);
	extern decltype(&CallC71A0) originalC71A0;

	/**
	 * @brief Stops a crash at 0xC608D in content.dll. The function belongs to the behaviour of NPCs.
	 * @param argument1 Goes to the function of the game as it is, like all others that are not explained.
	 * @param argument2 The same.
	 * @param zone The zone, which gets into the log.
	 * @param argument4 The same.
	 * @param argument5 The same.
	 * @param argument6 The same.
	 * @return What the function returns, or 0 after a crash.
	 */
	int __cdecl CallC4800(const int* argument1, const int* argument2, const int* zone, const double* argument4, int argument5, int argument6);
	extern decltype(&CallC4800) originalC4800;

	/** @brief Replaces "mov edi, eax; mov edx, [edi]; mov ecx, edi" in content.dll. Ends the server with a hint if the game has not found a formation. */
	void NakedCheckFormation();

	// ModelCrashes.cpp

	/** @brief Replaces "mov eax, [eax+10h]; test eax, eax" in engbase.dll. */
	void NakedCall124BD();

	/** @brief Replaces "mov eax, [eax+28h]; ret 8" in engbase.dll. */
	void NakedJump11A6D();

	/**
	 * @brief Replaces GetRoot of the game. This stops crashes at 0x124BD in engbase.dll, too.
	 * @param child The object.
	 * @return The root of the object, or the object itself after a crash.
	 */
	CObject* __cdecl FindRoot(const CObject* child);

	// CharacterList.cpp

	/** @brief Replaces "jbe" and "mov [ebx+0Ch], 16h" in RemoteClient.dll. Leaves the function of the game if a text does not fit into the buffer. */
	void NakedCheckSpaceForText();
	extern const void* leaveCharacterList; // where the function of the game goes on if there is no space

	// Clock.cpp

	/**
	 * @brief Replaces Timing::seconds of the game. The clock can be wrong if there are several processors, or in a virtual machine.
	 * @param ticks The time that has passed. It is corrected if it makes no sense.
	 * @return The time in seconds.
	 */
	double __cdecl GetSeconds(int64& ticks);

	// Reputation.cpp

	/**
	 * @brief Replaces the function that forgets a reputation, and frees the memory that the server forgets.
	 * @param vibe The reputation.
	 * @return What the function of the game returns.
	 */
	int __cdecl FreeReputationVibe(int const& vibe);

	/** @brief Calls LoadReputationFromCharacterFile before the function of the game, and leaves that out if the reputation is not valid. */
	void NakedLoadReputationFromCharacterFile();
	extern FARPROC originalLoadReputationFromCharacterFile;
} // namespace Fixes
