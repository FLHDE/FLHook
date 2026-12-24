#include "Hooks/Engine/Engine.hpp"

// Fixes for mistakes of the server

namespace IEngineHook
{
	int __cdecl FreeReputationVibe(int const& p1)
	{
		using FreeMemory = void(__cdecl*)(const int&);
		reinterpret_cast<FreeMemory>(SRV_ADDR(0x65C20))(p1);
		return Reputation::Vibe::Free(p1);
	}

	/** @brief The reputation with a faction, while the server reads a character file. */
	struct LOAD_REP_DATA
	{
		uint iRepId;
		float fAttitude;
	};

	/** @brief The reputations that were read so far. */
	struct REP_DATA_LIST
	{
		uint iDunno;
		LOAD_REP_DATA* begin;
		LOAD_REP_DATA* end;
	};

	/**
	 * @brief Checks whether a reputation in the file of a character is valid, because one that is not would crash the server.
	 * @param savedReps The reputations that have been read already.
	 * @param repToSave The next one.
	 * @return False if it has to be left out.
	 */
	bool __stdcall LoadReputationFromCharacterFile(REP_DATA_LIST* savedReps, LOAD_REP_DATA* repToSave)
	{
		if (repToSave->iRepId == 0xFFFFFFFF)
			return false; // there is no such faction

		LOAD_REP_DATA* repIt = savedReps->begin;

		while (repIt != savedReps->end)
		{
			if (repIt->iRepId == repToSave->iRepId)
				return false; // it is in the list already

			repIt++;
		}

		return true;
	}

	FARPROC g_OldLoadReputationFromCharacterFile;

	__declspec(naked) void Naked__LoadReputationFromCharacterFile()
	{
		__asm {
        push ecx // the object, which the call may change
        push [esp+4+4+8] // the reputation
        push ecx // the list
        call LoadReputationFromCharacterFile
        pop ecx
        test al, al
        jz abort_lbl
        jmp [g_OldLoadReputationFromCharacterFile]
abort_lbl:
        ret 0x0C
		}
	}
} // namespace IEngineHook
