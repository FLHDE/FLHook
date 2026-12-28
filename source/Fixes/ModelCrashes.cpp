#include "Fixes/CrashLog.hpp"
#include "Fixes/ReplacedFunctions.hpp"

// Models in engbase.dll that are not complete

namespace Fixes
{
	/**
	 * @brief Finds the name that belongs to a part.
	 * @param address Where the pointer to the part is.
	 * @return The name, or an empty text.
	 */
	static const char* GetPartName(const BYTE* address)
	{
		const auto* names = *reinterpret_cast<const char* const* const*>(address);
		return names && names[1] ? names[1] : "";
	}

	/**
	 * @brief Reads the value for NakedCall124BD. Writes to the log if that crashes.
	 * @param data The object that the value is in.
	 * @return The value, or null after a crash.
	 */
	static const BYTE* __stdcall Read124BD(const BYTE* data)
	{
		// These stay from the last time, which is the best hint if this one cannot be read
		static char model[256];
		static char part[256];
		__try
		{
			strncpy_s(model, GetPartName(data + 12), _TRUNCATE);
			strncpy_s(part, GetPartName(data + 8), _TRUNCATE);
			return *reinterpret_cast<const BYTE* const*>(data + 16);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			AddCrashLog("Exception/Crash suppression engbase.dll:0x124BD");
			AddCrashLog("Cmp=%s Part=%s", model, part);
			return nullptr;
		}
	}

	/** @brief Replaces "mov eax, [eax+10h]; test eax, eax" in engbase.dll. */
	__declspec(naked) void NakedCall124BD()
	{
		__asm {
        push eax
        call Read124BD
        test eax, eax
        ret
		}
	}

	/**
	 * @brief Reads the value for NakedJump11A6D. Writes to the log if that crashes.
	 * @param data The object that the value is in.
	 * @return The value, or 0 after a crash.
	 */
	static DWORD __stdcall Read11A6D(const BYTE* data)
	{
		__try
		{
			return *reinterpret_cast<const DWORD*>(data + 0x28);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			AddCrashLog("Exception/Crash suppression engbase.dll:0x11A6D");
			return 0;
		}
	}

	__declspec(naked) void NakedJump11A6D()
	{
		__asm {
        push eax
        call Read11A6D
        ret 8
		}
	}

	/** @brief Replaces GetRoot of the game. */
	CObject* __cdecl FindRoot(const CObject* child)
	{
		__try
		{
			return GetRoot(child);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			// Only the address, because the object can be what caused the crash
			AddCrashLog("Exception/Crash suppression in GetRoot(child=%p)", child);
			return const_cast<CObject*>(child);
		}
	}
} // namespace Fixes
