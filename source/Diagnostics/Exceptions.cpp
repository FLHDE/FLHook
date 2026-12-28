#include "Diagnostics/Exceptions.hpp"
#include "ExceptionInfo.hpp"
#include <span>

#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
	#include <DbgHelp.h>

	#include <cstring>

/** @brief Writes a file about a crash, which can be opened in Visual Studio. */
void WriteMiniDump(SEHException* ex)
{
	AddLog(LogType::Normal, LogLevel::Err, "Attempting to write minidump...");
	HMODULE library = ::LoadLibrary("DBGHELP.DLL");
	if (library)
	{
		auto* writeDump = reinterpret_cast<decltype(&MiniDumpWriteDump)>(::GetProcAddress(library, "MiniDumpWriteDump"));
		if (writeDump)
		{
			char dumpPath[_MAX_PATH];
			char firstDumpPath[_MAX_PATH];

			time_t now = time(nullptr);
			tm time;
			localtime_s(&time, &now);
			strftime(firstDumpPath, sizeof(firstDumpPath), "./logs/debug/flserver_%d.%m.%Y_%H.%M.%S", &time);

			int number = 1;
			do
			{
				sprintf_s(dumpPath, "%s-%d.dmp", firstDumpPath, number);
				number++;
			} while (FileExists(dumpPath));

			HANDLE file = ::CreateFile(dumpPath, GENERIC_WRITE, FILE_SHARE_WRITE, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);

			if (file != INVALID_HANDLE_VALUE)
			{
				_MINIDUMP_EXCEPTION_INFORMATION exceptionInfo {};

				if (ex)
				{
					exceptionInfo.ThreadId = ::GetCurrentThreadId();
					EXCEPTION_POINTERS pointers;
					pointers.ContextRecord = &ex->context;
					pointers.ExceptionRecord = &ex->record;
					exceptionInfo.ExceptionPointers = &pointers;
					exceptionInfo.ClientPointers = NULL;
					writeDump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpNormal, &exceptionInfo, nullptr, nullptr);
				}
				else
				{
					writeDump(GetCurrentProcess(), GetCurrentProcessId(), file, MiniDumpNormal, nullptr, nullptr, nullptr);
				}
				::CloseHandle(file);

				AddLog(LogType::Normal, LogLevel::Err, std::format("Minidump '{}' written.", dumpPath));
			}
		}
	}
}

/** @brief A place in the code of a DLL. */
struct CodeLocation
{
	uint offset = 0;
	std::string module; // the complete path
};

/**
 * @brief Finds which DLL an address belongs to, because only the distance from its start is the same each time.
 * @param address The address.
 * @return The path of the DLL, and the distance from where it was loaded.
 */
static CodeLocation GetCodeLocation(uint address)
{
	HMODULE module = nullptr;
	GetModuleHandleEx(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<const char*>(address), &module);
	if (!module)
		return {};

	char path[MAX_PATH] = "";
	GetModuleFileName(module, path, sizeof(path));
	return {address - reinterpret_cast<uint>(module), path};
}

/**
 * @brief Logs the type, the text and the origin of an exception that was thrown with "throw".
 * @param exception The exception.
 * @param context The registers at that moment.
 */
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

	// C++ throws its exceptions with RaiseException in kernel32, so that would always be the address. ebp leads to the function that has thrown it.
	const uint* frame = *reinterpret_cast<uint**>(context.Ebp);
	const auto [offset, module] = GetCodeLocation(frame[1]);

	AddLog(LogType::Normal,
	    LogLevel::Debug,
	    std::format("Name=\"{}\" Message=\"{}\" Offset=0x{:08X} Module=\"{}\"", name, message, offset, module.substr(module.rfind('\\') + 1)));
}

/** @brief Writes details about a crash to the log. */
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
		const _CONTEXT& registers = ex->context;

		const auto [offset, module] = GetCodeLocation(reinterpret_cast<uint>(exception.ExceptionAddress));
		AddLog(LogType::Normal, LogLevel::Debug, std::format("Code={:X} Offset={:X} Module=\"{}\"", exception.ExceptionCode, offset, module));

		constexpr DWORD cppException = 0xE06D7363;
		if (exception.ExceptionCode == cppException && exception.NumberParameters == 3)
			AddCppExceptionLog(exception, registers);

		void* callers[62];
		const int count = CaptureStackBackTrace(0, 62, callers, nullptr);
		for (int i = 0; i < count; i++)
			AddLog(LogType::Normal, LogLevel::Debug, std::format("{} called from {:#X}", i, reinterpret_cast<uint>(callers[i])));

		AddLog(LogType::Normal,
		    LogLevel::Debug,
		    std::format("eax={:X} ebx={:X} ecx={:X} edx={:X} edi={:X} esi={:X} ebp={:X} eip={:X} esp={:X}",
		        registers.Eax,
		        registers.Ebx,
		        registers.Ecx,
		        registers.Edx,
		        registers.Edi,
		        registers.Esi,
		        registers.Ebp,
		        registers.Eip,
		        registers.Esp));
	}
	catch (...)
	{
		AddLog(LogType::Normal, LogLevel::Trace, "Exception in AddExceptionInfoLog!");
	}
}

/** @brief Writes details about the crash that is being handled to the log. */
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

/** @brief Writes a file about a crash that nobody has caught. */
LONG WINAPI WriteDumpOfCrash(EXCEPTION_POINTERS* exception)
{
	AddLog(LogType::Normal, LogLevel::Critical, "!!TOP LEVEL EXCEPTION!!");
	SEHException ex(0, exception);
	WriteMiniDump(&ex);
	return EXCEPTION_EXECUTE_HANDLER;
}

/** @brief Replaces the function of Windows that sets a function for crashes, so that ours stays. */
LPTOP_LEVEL_EXCEPTION_FILTER WINAPI KeepExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER /*filter*/)
{
	return nullptr;
}

#endif
