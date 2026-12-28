// The known crashes of the server. The code of the game is changed so that it calls the functions here, which catch the crash.

#include "CrashCatcher.hpp"

namespace Plugins::CrashCatcher
{
	static PatchList patches;

	/**
	 * @brief Writes into a file of its own, and only does what is safe even if the crash has damaged something.
	 * @param format The text, as for printf.
	 */
	static void AddCrashLog(const char* format, ...)
	{
		char text[1024];
		va_list arguments = nullptr;
		va_start(arguments, format);
		_vsnprintf_s(text, _TRUNCATE, format, arguments);
		va_end(arguments);

		FILE* file = nullptr;
		fopen_s(&file, "logs\\crashes.log", "a");
		if (!file)
			return;

		const time_t now = time(nullptr);
		tm local {};
		localtime_s(&local, &now);
		char date[64];
		strftime(date, sizeof(date), "%d.%m.%Y %H:%M:%S", &local);
		fprintf(file, "[%s] %s\n", date, text);
		fclose(file);
	}

	/**
	 * @brief Writes a crash to the log. It has to be in the filter of __except, because the details are only known there.
	 * @param crash The details.
	 * @return That the crash is handled.
	 */
	static int LogDetails(EXCEPTION_POINTERS* crash)
	{
		SEHException ex(crash->ExceptionRecord->ExceptionCode, crash);
		AddExceptionInfoLog(&ex);
		return EXCEPTION_EXECUTE_HANDLER;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Functions of content.dll that crash sometimes
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/* Functions of an object get it in the register ecx. Only __fastcall can do the same outside of a class. Its second parameter is the register edx, which is
	 * not used. */

	using FunctionEB330 = char(__fastcall*)(void* object, void* unused, int);
	static FunctionEB330 originalEB330 = nullptr;

	/**
	 * @brief Stops a crash at 0xEB4B5 in content.dll.
	 * @param object The object, in the register ecx.
	 * @param unused The register edx, which has nothing of interest.
	 * @param argument Goes to the function of the game as it is.
	 * @return What the function returns, or 0 after a crash.
	 */
	static char __fastcall CallEB330(void* object, void* unused, int argument)
	{
		__try
		{
			return originalEB330(object, unused, argument);
		}
		__except (LogDetails(GetExceptionInformation()))
		{
			AddCrashLog("Exception/Crash suppression content.dll:0xEB4B5");
			return 0;
		}
	}

	using FunctionD8DD0 = void(__fastcall*)(void* object, void* unused, int, int);
	static FunctionD8DD0 originalD8DD0 = nullptr;

	/**
	 * @brief Stops a crash at 0xD8E14 in content.dll.
	 * @param object The object, in the register ecx.
	 * @param unused The register edx, which has nothing of interest.
	 * @param argument1 Goes to the function of the game as it is.
	 * @param argument2 The same.
	 */
	static void __fastcall CallD8DD0(void* object, void* unused, int argument1, int argument2)
	{
		__try
		{
			originalD8DD0(object, unused, argument1, argument2);
		}
		__except (LogDetails(GetExceptionInformation()))
		{
			AddCrashLog("Exception/Crash suppression content.dll:0xD8E14");
		}
	}

	using FunctionC71A0 = void(__cdecl*)(int);
	static FunctionC71A0 originalC71A0 = nullptr;

	/**
	 * @brief Stops a crash at 0xC71AE in content.dll.
	 * @param argument Goes to the function of the game as it is.
	 */
	static void __cdecl CallC71A0(int argument)
	{
		__try
		{
			originalC71A0(argument);
		}
		__except (LogDetails(GetExceptionInformation()))
		{
			AddCrashLog("Exception/Crash suppression content.dll:0xC71AE");
		}
	}

	// Belongs to the behaviour of NPCs
	using FunctionC4800 = int(__cdecl*)(const int*, const int*, const int* zone, const double*, int, int);
	static FunctionC4800 originalC4800 = nullptr;

	/**
	 * @brief Stops a crash at 0xC608D in content.dll.
	 * @param argument1 Goes to the function of the game as it is, like all others that are not explained.
	 * @param argument2 The same.
	 * @param zone The zone, which gets into the log.
	 * @param argument4 The same.
	 * @param argument5 The same.
	 * @param argument6 The same.
	 * @return What the function returns, or 0 after a crash.
	 */
	static int __cdecl CallC4800(const int* argument1, const int* argument2, const int* zone, const double* argument4, int argument5, int argument6)
	{
		__try
		{
			return originalC4800(argument1, argument2, zone, argument4, argument5, argument6);
		}
		__except (LogDetails(GetExceptionInformation()))
		{
			AddCrashLog("Exception/Crash suppression content.dll:0xC608D(zone=%08x)", zone ? *zone : 0);
			return 0;
		}
	}

	/** @brief Ends the server because a formation is missing, with a hint in the log. It would crash otherwise. */
	[[noreturn]] static void __stdcall StopWithoutFormation()
	{
		AddLog(LogType::Normal,
		    LogLevel::Err,
		    "Exception/Crash in content.dll:0x47bc4 - probably missing formation in faction_props.ini/formations.ini - exiting");
		exit(-1);
	}

	/** @brief Replaces "mov edi, eax; mov edx, [edi]; mov ecx, edi" in content.dll. Checks whether the game has found the formation. */
	static __declspec(naked) void CheckFormation()
	{
		__asm {
        test eax, eax
        jz will_crash
        mov edi, eax
        mov edx, [edi]
        mov ecx, edi
        ret
will_crash:
        call StopWithoutFormation
        xor ecx, ecx
        ret
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Models in engbase.dll that are not complete
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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
	 * @brief Reads the value for Call124BD. Writes to the log if that crashes.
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
	static __declspec(naked) void Call124BD()
	{
		__asm {
        push eax
        call Read124BD
        test eax, eax
        ret
		}
	}

	/**
	 * @brief Reads the value for Jump11A6D. Writes to the log if that crashes.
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

	/** @brief Replaces "mov eax, [eax+28h]; ret 8" in engbase.dll. */
	static __declspec(naked) void Jump11A6D()
	{
		__asm {
        push eax
        call Read11A6D
        ret 8
		}
	}

	/**
	 * @brief Replaces GetRoot of the game. This stops crashes at 0x124BD in engbase.dll, too.
	 * @param child The object.
	 * @return The root of the object, or the object itself after a crash.
	 */
	static CObject* __cdecl FindRoot(const CObject* child)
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

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The list of characters in RemoteClient.dll
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/* The server writes the list of characters into a buffer of 10,240 bytes on the stack, and tries again with a larger one if the list does not fit. It
	 * checks the space for each value, but copies the name and the description of a character even if there is none. That overwrites the return address behind
	 * the buffer, so the server crashes when a player with a long list logs in. It takes several characters with a lot of different equipment and cargo, and
	 * one of the two texts has to be exactly at the end of the buffer. */

	static const void* leaveCharacterList = nullptr;

	/** @brief Replaces "jbe" and "mov [ebx+0Ch], 16h" in front of both copies. Leaves the function of the game if the text does not fit. */
	static __declspec(naked) void CheckSpaceForText()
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

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Time
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Replaces Timing::seconds of the game. The clock can be wrong if there are several processors, or in a virtual machine.
	 * @param ticks The time that has passed. It is corrected if it makes no sense.
	 * @return The time in seconds.
	 */
	static double __cdecl GetSeconds(int64& ticks)
	{
		double seconds = Timing::seconds(ticks);
		if (seconds < 0 || seconds > 10.0)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Time delta invalid seconds={:.2f} ticks_delta={}", seconds, ticks));
			ticks = 1000000;
			seconds = Timing::seconds(ticks);
		}
		else if (seconds > 1.0)
			AddLog(LogType::Normal, LogLevel::Err, std::format("Time lag detected seconds={:.2f} ticks_delta={}", seconds, ticks));
		return seconds;
	}

	void InstallPatches(const Config& config)
	{
		patches.Undo();

		// The distances of NPCs. For their visibility the server compares the square.
		if (config.npcVisibilityDistance > 0)
			patches.WriteValue(SRV_ADDR(0x86AEC), config.npcVisibilityDistance * config.npcVisibilityDistance);
		if (config.npcPersistDistance > 0)
			patches.WriteValue(CONTENT_ADDR(0xD3D6E), config.npcPersistDistance);
		if (config.npcSpawnDistance > 0)
			patches.WriteValue(CONTENT_ADDR(0x58F46), config.npcSpawnDistance);

		patches.ReplacePointer(SRV_ADDR(0x84018), FindRoot);
		patches.ReplacePointer(FLSERVER_ADDR(0x1B0A0), GetSeconds);

		patches.ReplaceCall(CONTENT_ADDR(0xC608D), CallC4800, &originalC4800);

		// The server crashes if something has the wrong destructible archetype (for example Newark is fuchu_core with hit_pts = 0), and a player
		// starts from the nearest base with this archetype (Manhattan). It also happens if several players die in the death zone of a planet, or if stations in
		// a zone do not have the same reputation as on the client.
		patches.Write(CONTENT_ADDR(0xC457F), {0x74, 0x11, 0xEB, 0x05});

		// This has to do with NPCs and what they say. What is missing there is where they come from, where they go to and their cargo.
		patches.Write(CONTENT_ADDR(0x47BC2), {0x90});
		patches.Call(CONTENT_ADDR(0x47BC3), CheckFormation);

		patches.ReplacePointer(CONTENT_ADDR(0x11C970), CallEB330, &originalEB330);
		patches.ReplacePointer(CONTENT_ADDR(0x11CA00), CallEB330);

		patches.ReplaceCall(CONTENT_ADDR(0x5ED4B), CallD8DD0, &originalD8DD0);
		patches.ReplaceCall(CONTENT_ADDR(0xBD96A), CallD8DD0);

		patches.ReplaceCall(CONTENT_ADDR(0xBDC80), CallC71A0, &originalC71A0);
		for (const DWORD call : {0xBDCF9, 0xBE41C, 0xC67E2, 0xC6AA5, 0xC6BE8, 0xC6F71, 0xC702A, 0xC713B, 0xC7180})
			patches.ReplaceCall(CONTENT_ADDR(call), CallC71A0);

		const HMODULE engine = GetModuleHandle("engbase.dll");
		patches.Call(ModuleAddress(engine, 0x124BD), Call124BD);
		patches.Write(ModuleAddress(engine, 0x11A6D), {0x90});
		patches.Jump(ModuleAddress(engine, 0x11A6E), Jump11A6D);

		leaveCharacterList = RC_ADDR(0x12638);
		patches.Call(RC_ADDR(0x11C84), CheckSpaceForText); // the name
		patches.Call(RC_ADDR(0x11D0C), CheckSpaceForText); // the description
		patches.Write(RC_ADDR(0x11D11), {0x90, 0x90, 0x90, 0x90});
	}
} // namespace Plugins::CrashCatcher
