#include "Admin/AdminConsole.hpp"

#include <intrin.h>

using AdminConsole::Color;

//! Writes a line that starts with the time and the DLL that the address is in.
static void Log(Color color, const std::string& text, void* caller)
{
	std::string source;
	HMODULE dll = nullptr;
	char path[MAX_PATH];
	if (RtlPcToFileHeader(caller, reinterpret_cast<void**>(&dll)) && GetModuleFileName(dll, path, MAX_PATH))
		source = std::format("({}{}) ", wstos(GetTimeString(FLHookConfig::i()->general.localTime)), std::filesystem::path(path).filename().string());

	AdminConsole::Write(color, source + text);
}

void Console::ConPrint(const std::string& str)
{
	Log(Color::StrongWhite, str, _ReturnAddress());
}

void Console::ConErr(const std::string& str)
{
	Log(Color::StrongRed, "ERR: " + str, _ReturnAddress());
}

void Console::ConWarn(const std::string& str)
{
	Log(Color::StrongYellow, "WARN: " + str, _ReturnAddress());
}

void Console::ConInfo(const std::string& str)
{
	Log(Color::StrongCyan, "INFO: " + str, _ReturnAddress());
}

void Console::ConDebug(const std::string& str)
{
	if (FLHookConfig::i()->general.debugMode)
		Log(Color::StrongGreen, "DEBUG: " + str, _ReturnAddress());
}
