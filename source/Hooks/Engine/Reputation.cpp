#include "Hooks/Engine/Engine.hpp"

// Fixes for mistakes of the server

namespace IEngineHook
{
	int __cdecl FreeReputationVibe(int const& vibe)
	{
		using FreeMemory = void(__cdecl*)(const int&);
		reinterpret_cast<FreeMemory>(SRV_ADDR(0x65C20))(vibe);
		return Reputation::Vibe::Free(vibe);
	}

	/** @brief The reputation with a faction, while the server reads a character file. */
	struct LOAD_REP_DATA
	{
		uint factionId;
		float attitude;
	};

	/** @brief The reputations that were read so far. */
	struct REP_DATA_LIST
	{
		uint unknown;
		LOAD_REP_DATA* begin;
		LOAD_REP_DATA* end;
	};

	/**
	 * @brief Checks whether a reputation in the file of a character is valid, because one that is not would crash the server.
	 * @param savedReputations The reputations that have been read already.
	 * @param reputation The next one.
	 * @return False if it has to be left out.
	 */
	bool __stdcall LoadReputationFromCharacterFile(REP_DATA_LIST* savedReputations, LOAD_REP_DATA* reputation)
	{
		if (reputation->factionId == 0xFFFFFFFF)
			return false; // there is no such faction

		LOAD_REP_DATA* saved = savedReputations->begin;

		while (saved != savedReputations->end)
		{
			if (saved->factionId == reputation->factionId)
				return false; // it is in the list already

			saved++;
		}

		return true;
	}

	FARPROC originalLoadReputationFromCharacterFile;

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
        jmp [originalLoadReputationFromCharacterFile]
abort_lbl:
        ret 0x0C
		}
	}
} // namespace IEngineHook
