#include "Fixes/CrashLog.hpp"
#include "Fixes/ReplacedFunctions.hpp"

namespace Fixes
{
	decltype(&CallEB330) originalEB330;
	decltype(&CallD8DD0) originalD8DD0;
	decltype(&CallC71A0) originalC71A0;
	decltype(&CallC4800) originalC4800;

	char __fastcall CallEB330(void* object, void* unused, int argument)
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

	void __fastcall CallD8DD0(void* object, void* unused, int argument1, int argument2)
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

	void __cdecl CallC71A0(int argument)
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

	int __cdecl CallC4800(const int* argument1, const int* argument2, const int* zone, const double* argument4, int argument5, int argument6)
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

	__declspec(naked) void NakedCheckFormation()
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
} // namespace Fixes
