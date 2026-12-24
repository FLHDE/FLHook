#pragma once

// Catching exceptions, also those of Windows such as access violations, and writing them to the log

#include <FLHook/Diagnostics/Logging.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <eh.h>
#include <exception>
#include <format>

#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
	#pragma warning(disable : 4091)
	#include <DbgHelp.h>

struct SEHException
{
	SEHException(uint code, EXCEPTION_POINTERS* ep) : code(code), record(*ep->ExceptionRecord), context(*ep->ContextRecord) {}

	SEHException() = default;

	uint code;
	EXCEPTION_RECORD record;
	CONTEXT context;

	static void Translator(uint code, EXCEPTION_POINTERS* ep) { throw SEHException(code, ep); }
};

DLL void WriteMiniDump(SEHException* ex);
DLL void AddExceptionInfoLog();
DLL void AddExceptionInfoLog(SEHException* ex);
	#define TRY_HOOK \
		try          \
		{            \
			_set_se_translator(SEHException::Translator);
	#define CATCH_HOOK(e)                                                                                                                         \
		}                                                                                                                                         \
		catch (SEHException & ex)                                                                                                                 \
		{                                                                                                                                         \
			e;                                                                                                                                    \
			AddLog(LogType::Normal,                                                                                                               \
			    LogLevel::Err,                                                                                                                    \
			    std::format("ERROR: SEH Exception in {} on line {}; minidump may contain more information.", __FUNCTION__, __LINE__));            \
			AddExceptionInfoLog(&ex);                                                                                                             \
		}                                                                                                                                         \
		catch (std::exception & ex)                                                                                                               \
		{                                                                                                                                         \
			e;                                                                                                                                    \
			AddLog(LogType::Normal, LogLevel::Err, std::format("ERROR: STL Exception in {} on line {}: {}.", __FUNCTION__, __LINE__, ex.what())); \
			AddExceptionInfoLog(0);                                                                                                               \
		}                                                                                                                                         \
		catch (...)                                                                                                                               \
		{                                                                                                                                         \
			e;                                                                                                                                    \
			AddLog(LogType::Normal, LogLevel::Err, std::format("ERROR: Exception in {} on line {}.", __FUNCTION__, __LINE__));                    \
			AddExceptionInfoLog(0);                                                                                                               \
		}

	#define LOG_EXCEPTION                                                                               \
		{                                                                                               \
			AddLog(LogType::Normal, LogLevel::Err, std::format("ERROR Exception in {}", __FUNCTION__)); \
			AddExceptionInfoLog();                                                                      \
		}
#else
	#define TRY_HOOK try
	#define CATCH_HOOK(e)                                                                                \
		catch (...)                                                                                      \
		{                                                                                                \
			e;                                                                                           \
			AddLog(LogType::Normal, LogLevel::Err, std::format("ERROR: Exception in {}", __FUNCTION__)); \
		}
#endif
