#include "Admin/AdminConsole.hpp"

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

/** @brief Writes a line to the console. */
void Console::ConPrint(const std::string& text)
{
	Log(Color::StrongWhite, text, _ReturnAddress());
}

/** @brief Writes an error to the console. */
void Console::ConErr(const std::string& text)
{
	Log(Color::StrongRed, "ERR: " + text, _ReturnAddress());
}

/** @brief Writes a warning to the console. */
void Console::ConWarn(const std::string& text)
{
	Log(Color::StrongYellow, "WARN: " + text, _ReturnAddress());
}

/** @brief Writes an information to the console. */
void Console::ConInfo(const std::string& text)
{
	Log(Color::StrongCyan, "INFO: " + text, _ReturnAddress());
}

/** @brief Writes a line to the console if the debug mode is on. */
void Console::ConDebug(const std::string& text)
{
	if (FLHookConfig::Get()->general.debugMode)
		Log(Color::StrongGreen, "DEBUG: " + text, _ReturnAddress());
}
