#include "Global.hpp"
#include "ExceptionInfo.h"
#include <span>

#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
	#include <psapi.h>

HMODULE GetModuleAddr(uint iAddr)
{
	HMODULE hModArr[1024];
	DWORD iArrSizeNeeded = 0;
	HANDLE hProcess = GetCurrentProcess();
	if (EnumProcessModules(hProcess, hModArr, sizeof(hModArr), &iArrSizeNeeded))
	{
		iArrSizeNeeded = std::min<DWORD>(iArrSizeNeeded, sizeof(hModArr));
		iArrSizeNeeded /= sizeof(HMODULE);
		for (uint i = 0; i < iArrSizeNeeded; i++)
		{
			MODULEINFO mi;
			if (GetModuleInformation(hProcess, hModArr[i], &mi, sizeof(mi)))
			{
				if (((uint)mi.lpBaseOfDll) < iAddr && (uint)mi.lpBaseOfDll + (uint)mi.SizeOfImage > iAddr)
				{
					return hModArr[i];
				}
			}
		}
	}
	return nullptr;
}

	#include "dbghelp.h"

	#include <cstring>

void WriteMiniDump(SEHException* ex)
{
	AddLog(LogType::Normal, LogLevel::Err, "Attempting to write minidump...");
	HMODULE hDll = ::LoadLibrary("DBGHELP.DLL");
	if (hDll)
	{
		auto* pDump = reinterpret_cast<decltype(&MiniDumpWriteDump)>(::GetProcAddress(hDll, "MiniDumpWriteDump"));
		if (pDump)
		{
			// put the dump file in the flhook logs/debug directory
			char szDumpPath[_MAX_PATH];
			char szDumpPathFirst[_MAX_PATH];

			time_t tNow = time(nullptr);
			tm t;
			localtime_s(&t, &tNow);
			strftime(szDumpPathFirst, sizeof(szDumpPathFirst), "./logs/debug/flserver_%d.%m.%Y_%H.%M.%S", &t);

			int n = 1;
			do
			{
				sprintf_s(szDumpPath, "%s-%d.dmp", szDumpPathFirst, n);
				n++;
			} while (FileExists(szDumpPath));

			// create the file
			HANDLE hFile = ::CreateFile(szDumpPath, GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

			if (hFile != INVALID_HANDLE_VALUE)
			{
				_MINIDUMP_EXCEPTION_INFORMATION ExInfo {};

				if (ex)
				{
					ExInfo.ThreadId = ::GetCurrentThreadId();
					EXCEPTION_POINTERS ep;
					ep.ContextRecord = &ex->context;
					ep.ExceptionRecord = &ex->record;
					ExInfo.ExceptionPointers = &ep;
					ExInfo.ClientPointers = NULL;
					pDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, MiniDumpNormal, &ExInfo, nullptr, nullptr);
				}
				else
				{
					pDump(GetCurrentProcess(), GetCurrentProcessId(), hFile, MiniDumpNormal, nullptr, nullptr, nullptr);
				}
				::CloseHandle(hFile);

				AddLog(LogType::Normal, LogLevel::Err, std::format("Minidump '{}' written.", szDumpPath));
			}
		}
	}
}

	#include <io.h>
	#include <shlwapi.h>

struct CodeLocation
{
	uint offset = 0;
	std::string module; // the complete path
};

static CodeLocation GetCodeLocation(uint address)
{
	const HMODULE module = GetModuleAddr(address);
	if (!module)
		return {};

	char path[MAX_PATH] = "";
	GetModuleFileName(module, path, sizeof(path));
	return {address - reinterpret_cast<uint>(module), path};
}

/// Logs the type, the text and the origin of an exception that was thrown with "throw".
static void AddCppExceptionLog(const EXCEPTION_RECORD& exception, const _CONTEXT& context)
{
	const auto* info = reinterpret_cast<const msvc__ThrowInfo*>(exception.ExceptionInformation[2]);
	if (!info || !info->pCatchableTypeArray)
		return;

	const std::span types(info->pCatchableTypeArray->arrayOfCatchableTypes, info->pCatchableTypeArray->nCatchableTypes);
	const char* name = types.empty() ? "" : types[0]->pType->name;

	// The second name is the one in the DLLs of the game
	const auto stdException = std::ranges::find_if(types,
	    [](const msvc__CatchableType* type) { return !strcmp(type->pType->name, ".?AVexception@std@@") || !strcmp(type->pType->name, ".?AVexception@@"); });
	const char* message = "";
	if (stdException != types.end())
		message = reinterpret_cast<const std::exception*>(exception.ExceptionInformation[1] + (*stdException)->thisDisplacement.mdisp)->what();

	// C++ exceptions are triggered by RaiseException in kernel32,
	// so use ebp to get the return address
	const uint* frame = *reinterpret_cast<uint**>(context.Ebp);
	const auto [offset, module] = GetCodeLocation(frame[1]);

	AddLog(LogType::Normal,
	    LogLevel::Debug,
	    std::format("Name=\"{}\" Message=\"{}\" Offset=0x{:08X} Module=\"{}\"", name, message, offset, module.substr(module.rfind('\\') + 1)));
}

void AddExceptionInfoLog(SEHException* ex)
{
	if (!ex)
	{
		AddExceptionInfoLog();
		return;
	}
	try
	{
		const EXCEPTION_RECORD& exception = ex->record;
		const _CONTEXT& reg = ex->context;

		const auto [offset, module] = GetCodeLocation(reinterpret_cast<uint>(exception.ExceptionAddress));
		AddLog(LogType::Normal, LogLevel::Debug, std::format("Code={:X} Offset={:X} Module=\"{}\"", exception.ExceptionCode, offset, module));

		constexpr DWORD cppException = 0xE06D7363;
		if (exception.ExceptionCode == cppException && exception.NumberParameters == 3)
			AddCppExceptionLog(exception, reg);

		void* callers[62];
		const int count = CaptureStackBackTrace(0, 62, callers, nullptr);
		for (int i = 0; i < count; i++)
			AddLog(LogType::Normal, LogLevel::Debug, std::format("{} called from {:#X}", i, reinterpret_cast<uint>(callers[i])));

		AddLog(LogType::Normal,
		    LogLevel::Debug,
		    std::format("eax={:X} ebx={:X} ecx={:X} edx={:X} edi={:X} esi={:X} ebp={:X} eip={:X} esp={:X}",
		        reg.Eax,
		        reg.Ebx,
		        reg.Ecx,
		        reg.Edx,
		        reg.Edi,
		        reg.Esi,
		        reg.Ebp,
		        reg.Eip,
		        reg.Esp));
	}
	catch (...)
	{
		AddLog(LogType::Normal, LogLevel::Trace, "Exception in AddExceptionInfoLog!");
	}
}

void AddExceptionInfoLog()
{
	const auto* record = GetCurrentExceptionRecord();
	const auto* context = GetCurrentExceptionContext();
	if (!record || !context) // Only the case outside of a catch block
	{
		AddLog(LogType::Normal, LogLevel::Debug, "No exception information available");
		return;
	}

	SEHException ex {};
	ex.context = *context;
	ex.record = *record;
	ex.code = record->ExceptionCode;

	AddExceptionInfoLog(&ex);
}

#endif
