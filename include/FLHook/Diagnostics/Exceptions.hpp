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

/** @brief A crash, as a C++ exception. */
struct SEHException
{
	/**
	 * @brief Copies what Windows knows about a crash.
	 * @param code The kind of crash.
	 * @param pointers Where it happened.
	 */
	SEHException(uint code, EXCEPTION_POINTERS* pointers) : code(code), record(*pointers->ExceptionRecord), context(*pointers->ContextRecord) {}

	SEHException() = default;

	uint code;
	EXCEPTION_RECORD record;
	CONTEXT context;

	/**
	 * @brief Turns a crash into an exception, so that it can be caught.
	 * @param code The kind of crash.
	 * @param pointers Where it happened.
	 */
	[[noreturn]] static void Translator(uint code, EXCEPTION_POINTERS* pointers)
	{
		// The function that has crashed can have left numbers in the registers for calculations. Without free registers, all later results would be wrong, for
		// example the positions of ships.
		__asm { emms }
		throw SEHException(code, pointers);
	}
};

/**
 * @brief Writes a file about a crash, which can be opened in Visual Studio.
 * @param ex The crash. With null, the file only has the state of the server.
 */
DLL void WriteMiniDump(SEHException* ex);

/** @brief Writes details about the crash that is being handled to the log. */
DLL void AddExceptionInfoLog();

/**
 * @brief Writes details about a crash to the log.
 * @param ex The crash, or null for the one that is being handled.
 */
DLL void AddExceptionInfoLog(SEHException* ex);
    /** @brief Starts a block of code in which a crash becomes an exception. CATCH_HOOK has to follow. */
	#define TRY_HOOK \
		try          \
		{            \
			_set_se_translator(SEHException::Translator);
    /**
     * @brief Writes any crash or exception since TRY_HOOK to the log, and goes on after it.
     * @param e What else has to be done then. It can be { }.
     */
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

    /** @brief Writes the exception to the log that a catch block has caught. */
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
