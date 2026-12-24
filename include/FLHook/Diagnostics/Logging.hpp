#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <string>
#include <variant>

enum class LogLevel : int
{
	Trace,
	Debug,
	Info,
	Warn,
	Err,
	Critical
};

enum class LogType : int
{
	Normal,
	Cheater,
	Kick,
	Connects,
	AdminCmds,
	UserLogCmds,
	SocketCmds,
	PerfTimers
};

DLL bool InitLogs();
DLL void AddLog(LogType LogType, LogLevel lvl, const std::string& str);

#ifdef FLHOOK
//! Whether anyone reads the debug messages. Use this if it takes time to put the message together.
bool IsDebugLogUsed();
#endif

DLL void HandleCheater(ClientId client, bool bBan, const std::string& reason);
DLL bool AddCheaterLog(const std::variant<uint, std::wstring>& player, const std::string& reason);
DLL bool AddKickLog(ClientId client, const std::string& reason);
DLL bool AddConnectLog(ClientId client, const std::string& reason);

//! Writes to the window of the server.
class DLL Console
{
  public:
	static void ConPrint(const std::string& str);
	static void ConErr(const std::string& str);
	static void ConWarn(const std::string& str);
	static void ConInfo(const std::string& str);
	static void ConDebug(const std::string& str);
};
