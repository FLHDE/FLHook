#include "Hooks/Engine/Engine.hpp"

// Fixes for mistakes of the server

namespace IEngineHook
{
	// Frees the memory that the server forgets
	int __cdecl FreeReputationVibe(int const& p1)
	{
		__asm {
        mov eax, p1
        push eax
        mov eax, [hModServer]
        add eax, 0x65C20
        call eax
        add esp, 4
		}

		return Reputation::Vibe::Free(p1);
	}

	// Leaves out factions of a character file that do not exist or are there twice
	struct LOAD_REP_DATA
	{
		uint iRepId;
		float fAttitude;
	};

	struct REP_DATA_LIST
	{
		uint iDunno;
		LOAD_REP_DATA* begin;
		LOAD_REP_DATA* end;
	};

	bool __stdcall LoadReputationFromCharacterFile(REP_DATA_LIST* savedReps, LOAD_REP_DATA* repToSave)
	{
		// check of the rep id is valid
		if (repToSave->iRepId == 0xFFFFFFFF)
			return false; // rep id not valid!

		LOAD_REP_DATA* repIt = savedReps->begin;

		while (repIt != savedReps->end)
		{
			if (repIt->iRepId == repToSave->iRepId)
				return false; // we already saved this rep!

			repIt++;
		}

		// everything seems fine, add
		return true;
	}

	FARPROC g_OldLoadReputationFromCharacterFile;

	__declspec(naked) void Naked__LoadReputationFromCharacterFile()
	{
		__asm {
        push ecx // save ecx because thiscall
        push [esp+4+4+8] // rep data
        push ecx // rep data list
        call LoadReputationFromCharacterFile
        pop ecx // recover ecx
        test al, al
        jz abort_lbl
        jmp [g_OldLoadReputationFromCharacterFile]
abort_lbl:
        ret 0x0C
		}
	}
} // namespace IEngineHook
