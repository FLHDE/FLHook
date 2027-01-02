#include "Admin/AdminConsole.hpp"
#include "Diagnostics/Console.hpp"

#include <intrin.h>

using AdminConsole::Color;

/**
 * @brief Writes a line that starts with the time and the name of a DLL.
 * @param color The color.
 * @param text The line.
 * @param caller An address in the DLL that writes the line.
 */
static void Log(Color color, const std::string& text, void* caller)
{
	std::string source;
	HMODULE dll = nullptr;
	char path[MAX_PATH];
	if (RtlPcToFileHeader(caller, reinterpret_cast<void**>(&dll)) && GetModuleFileName(dll, path, MAX_PATH))
		source = std::format("({}{}) ", ToNarrow(GetTimeString(FLHookConfig::Get()->general.localTime)), std::filesystem::path(path).filename().string());

	AdminConsole::Write(color, source + text);
}

/** @brief Writes a line to the console, in the color for its importance, and not to the log. */
void PrintToConsole(LogLevel level, const std::string& text, void* caller)
{
	switch (level)
	{
		case LogLevel::Debug:
			if (FLHookConfig::Get()->general.debugMode)
				Log(Color::StrongGreen, "DEBUG: " + text, caller);
			break;
		case LogLevel::Info:
			Log(Color::StrongCyan, "INFO: " + text, caller);
			break;
		case LogLevel::Warn:
			Log(Color::StrongYellow, "WARN: " + text, caller);
			break;
		case LogLevel::Critical:
		case LogLevel::Err:
			Log(Color::StrongRed, "ERR: " + text, caller);
			break;
		default:
			break;
	}
}

/** @brief Writes a line to the console. */
void Console::ConPrint(const std::string& text)
{
	Log(Color::StrongWhite, text, _ReturnAddress());
}

/** @brief Writes an error to the console and to the log. */
void Console::ConErr(const std::string& text)
{
	PrintToConsole(LogLevel::Err, text, _ReturnAddress());
	WriteToLog(LogLevel::Err, text);
}

/** @brief Writes a warning to the console and to the log. */
void Console::ConWarn(const std::string& text)
{
	PrintToConsole(LogLevel::Warn, text, _ReturnAddress());
	WriteToLog(LogLevel::Warn, text);
}

/** @brief Writes an information to the console. */
void Console::ConInfo(const std::string& text)
{
	PrintToConsole(LogLevel::Info, text, _ReturnAddress());
}

/** @brief Writes a line to the console if the debug mode is on. */
void Console::ConDebug(const std::string& text)
{
	PrintToConsole(LogLevel::Debug, text, _ReturnAddress());
}
