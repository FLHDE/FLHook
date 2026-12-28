#include "Fixes/ReplacedFunctions.hpp"

/* The server writes the list of characters into a buffer of 10,240 bytes on the stack, and tries again with a larger one if the list does not fit. It checks
 * the space for each value, but copies the name and the description of a character even if there is none. That overwrites the return address behind the buffer,
 * so the server crashes when a player with a long list logs in. It takes several characters with a lot of different equipment and cargo, and one of the two
 * texts has to be exactly at the end of the buffer. */

namespace Fixes
{
	const void* leaveCharacterList;

	/** @brief Replaces "jbe" and "mov [ebx+0Ch], 16h" in RemoteClient.dll. */
	__declspec(naked) void NakedCheckSpaceForText()
	{
		__asm {
        ja is_full
        ret
is_full:
        mov dword ptr [ebx + 0Ch], 16h
        add esp, 4
        jmp dword ptr [leaveCharacterList]
		}
	}
} // namespace Fixes
