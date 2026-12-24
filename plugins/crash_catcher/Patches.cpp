// The known crashes of the server. The code of the game is changed so that it calls the functions here, which catch the crash.

#include "CrashCatcher.h"

namespace Plugins::CrashCatcher
{
	static PatchList patches;

	/// Writes into a file of its own, and only does what is safe even if the crash has damaged something.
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

	/// For the filter of __except, because the details of a crash are only known there.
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

	/// Belongs to the behaviour of NPCs
	using FunctionC4800 = int(__cdecl*)(const int*, const int*, const int* zone, const double*, int, int);
	static FunctionC4800 originalC4800 = nullptr;

	static int __cdecl CallC4800(const int* a1, const int* a2, const int* zone, const double* a4, int a5, int a6)
	{
		__try
		{
			return originalC4800(a1, a2, zone, a4, a5, a6);
		}
		__except (LogDetails(GetExceptionInformation()))
		{
			AddCrashLog("Exception/Crash suppression content.dll:0xC608D(zone=%08x)", zone ? *zone : 0);
			return 0;
		}
	}

	static void __stdcall StopWithoutFormation()
	{
		AddLog(LogType::Normal,
		    LogLevel::Err,
		    "Exception/Crash in content.dll:0x47bc4 - probably missing formation in faction_props.ini/formations.ini - exiting");
		exit(-1);
	}

	/// Replaces "mov edi, eax; mov edx, [edi]; mov ecx, edi"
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

	/// The name that belongs to a part, or an empty text. The address is where the pointer to the part is.
	static const char* GetPartName(const BYTE* address)
	{
		const auto* names = *reinterpret_cast<const char* const* const*>(address);
		return names && names[1] ? names[1] : "";
	}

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

	/// Replaces "mov eax, [eax+10h]; test eax, eax"
	static __declspec(naked) void Call124BD()
	{
		__asm {
        push eax
        call Read124BD
        test eax, eax
        ret
		}
	}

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

	/// Replaces "mov eax, [eax+28h]; ret 8"
	static __declspec(naked) void Jump11A6D()
	{
		__asm {
        push eax
        call Read11A6D
        ret 8
		}
	}

	/// This stops crashes at engbase.dll:0x124BD, too.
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
	// Time
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/// The clock can be wrong if there are several processors, or in a virtual machine.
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

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

		// By adoxa: The server crashes if something has the wrong destructible archetype (for example Newark is fuchu_core with hit_pts = 0), and a player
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
	}
} // namespace Plugins::CrashCatcher
