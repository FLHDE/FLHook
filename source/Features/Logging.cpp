#include "Global.hpp"
#include "spdlog/async.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "spdlog/sinks/msvc_sink.h"
#include "spdlog/spdlog.h"

std::shared_ptr<spdlog::logger> FLHookLog = nullptr;
std::shared_ptr<spdlog::logger> CheaterLog = nullptr;
std::shared_ptr<spdlog::logger> KickLog = nullptr;
std::shared_ptr<spdlog::logger> ConnectsLog = nullptr;
std::shared_ptr<spdlog::logger> AdminCmdsLog = nullptr;
std::shared_ptr<spdlog::logger> SocketCmdsLog = nullptr;
std::shared_ptr<spdlog::logger> UserCmdsLog = nullptr;
std::shared_ptr<spdlog::logger> PerfTimersLog = nullptr;
std::shared_ptr<spdlog::logger> FLHookDebugLog = nullptr;
std::shared_ptr<spdlog::logger> WinDebugLog = nullptr;

namespace
{
	/// Create a directory tree without ever throwing. Returns true if the directory exists afterwards.
	bool EnsureDirectory(const std::filesystem::path& path)
	{
		std::error_code ec;
		std::filesystem::create_directories(path, ec);
		if (std::filesystem::exists(path))
			return true;

		Console::ConWarn(std::format("Unable to create the directory {} ({}).", path.string(), ec.message()));
		return false;
	}

	/// Open a file backed logger. FLHook is often installed somewhere the account running FLServer
	/// cannot write to, so a log file that cannot be opened leaves the logger null instead of taking
	/// the server down with it. Every use of these loggers is null guarded.
	std::shared_ptr<spdlog::logger> CreateFileLogger(const std::string& name, const std::string& fileName)
	{
		try
		{
			return spdlog::basic_logger_mt<spdlog::async_factory>(name, fileName);
		}
		catch (const std::exception& ex)
		{
			Console::ConWarn(std::format("Unable to open {} for writing ({}). {} messages will not be written to disk.", fileName, ex.what(), name));
			return nullptr;
		}
	}

	void LogTo(const std::shared_ptr<spdlog::logger>& logger, spdlog::level::level_enum level, const std::string& str)
	{
		if (logger)
			logger->log(level, str);
	}
} // namespace

bool InitLogs()
{
	bool allLogsOpened = EnsureDirectory("logs");

	FLHookLog = CreateFileLogger("FLHook", "logs/FLHook.log");
	CheaterLog = CreateFileLogger("flhook_cheaters", "logs/flhook_cheaters.log");
	KickLog = CreateFileLogger("flhook_kicks", "logs/flhook_kicks.log");
	ConnectsLog = CreateFileLogger("flhook_connects", "logs/flhook_connects.log");
	AdminCmdsLog = CreateFileLogger("flhook_admincmds", "logs/flhook_admincmds.log");
	SocketCmdsLog = CreateFileLogger("flhook_socketcmds", "logs/flhook_socketcmds.log");
	UserCmdsLog = CreateFileLogger("flhook_usercmds", "logs/flhook_usercmds.log");
	PerfTimersLog = CreateFileLogger("flhook_perftimers", "logs/flhook_perftimers.log");

	if (!FLHookLog || !CheaterLog || !KickLog || !ConnectsLog || !AdminCmdsLog || !SocketCmdsLog || !UserCmdsLog || !PerfTimersLog)
		allLogsOpened = false;

	try
	{
		spdlog::flush_on(spdlog::level::err);
		spdlog::flush_every(std::chrono::seconds(3));

		if (IsDebuggerPresent())
		{
			WinDebugLog = spdlog::create_async<spdlog::sinks::msvc_sink_mt>("windows_debug");
			if (WinDebugLog)
				WinDebugLog->set_level(spdlog::level::debug);
		}
	}
	catch (const std::exception& ex)
	{
		Console::ConWarn(std::format("Unable to configure log flushing: {}", ex.what()));
	}

	if (FLHookConfig::c()->general.debugMode)
	{
		char szDate[64];
		time_t tNow = time(nullptr);
		tm t;
		localtime_s(&t, &tNow);
		strftime(szDate, sizeof szDate, "%d.%m.%Y_%H.%M", &t);

		std::string sDebugLog = "./logs/debug/FLHookDebug_" + (std::string)szDate;
		sDebugLog += ".log";

		if (!EnsureDirectory("./logs/debug"))
		{
			allLogsOpened = false;
		}
		else
		{
			FLHookDebugLog = CreateFileLogger("async_file_logger", sDebugLog);
			if (FLHookDebugLog)
				FLHookDebugLog->set_level(spdlog::level::debug);
			else
				allLogsOpened = false;
		}
	}

	return allLogsOpened;
}

void LogDatabaseWarning(const std::string& message)
{
	Console::ConWarn(message);
}

bool IsDebugLogUsed()
{
	return FLHookConfig::i()->general.debugMode || FLHookDebugLog || IsDebuggerPresent();
}

void AddLog(LogType LogType, LogLevel lvl, const std::string& str)
{
	auto level = static_cast<spdlog::level::level_enum>(lvl);

	switch (LogType)
	{
		case LogType::Cheater:
			LogTo(CheaterLog, level, str);
			break;
		case LogType::Kick:
			LogTo(KickLog, level, str);
			break;
		case LogType::Connects:
			LogTo(ConnectsLog, level, str);
			break;
		case LogType::AdminCmds:
			LogTo(AdminCmdsLog, level, str);
			break;
		case LogType::UserLogCmds:
			LogTo(UserCmdsLog, level, str);
			break;
		case LogType::SocketCmds:
			LogTo(SocketCmdsLog, level, str);
			break;
		case LogType::PerfTimers:
			LogTo(PerfTimersLog, level, str);
			break;
		case LogType::Normal:
			switch (level)
			{
				case spdlog::level::debug:
					Console::ConDebug(str);
					break;
				case spdlog::level::info:
					Console::ConInfo(str);
					break;
				case spdlog::level::warn:
					Console::ConWarn(str);
					break;
				case spdlog::level::critical:
				case spdlog::level::err:
					Console::ConErr(str);
					break;
				default: ;
			}
			
			LogTo(FLHookLog, level, str);
			break;
		default:
			break;
	}

	if (lvl == LogLevel::Debug && FLHookDebugLog)
	{
		FLHookDebugLog->debug(str);
	}

	if (IsDebuggerPresent() && WinDebugLog)
	{
		WinDebugLog->debug(str);
	}

	if (lvl == LogLevel::Critical)
	{
		// Ensure all is flushed!
		spdlog::shutdown();
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

void HandleCheater(ClientId client, bool bBan, const std::string& reason)
{
	AddCheaterLog(client, reason);

	if (reason[0] != '#' && Players.GetActiveCharacterName(client))
	{
		std::wstring character = (wchar_t*)Players.GetActiveCharacterName(client);
		Hk::Message::MsgU(std::format(L"Possible cheating detected: {}", character));
	}

	if (bBan)
		Hk::Player::Ban(client, true);
	if (reason[0] != '#')
		Hk::Player::Kick(client);
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool AddCheaterLog(const std::variant<uint, std::wstring>& player, const std::string& wscReason)
{
	ClientId client = Hk::Client::ExtractClientID(player);

	CAccount* acc = Players.FindAccountFromClientID(client);
	std::wstring wscAccountDir = L"???";
	std::wstring wscAccountId = L"???";
	if (acc)
	{
		wscAccountDir = Hk::Client::GetAccountDirName(acc);
		wscAccountId = Hk::Client::GetAccountID(acc).value_or(L"???");
	}

	std::wstring wscHostName = L"???";
	std::wstring wscIp = L"???";

	wscHostName = ClientInfo[client].wscHostname;
	wscIp = Hk::Admin::GetPlayerIP(client);

	const std::wstring wscCharacterName = Hk::Client::GetCharacterNameByID(client).value_or(L"???");

	AddLog(LogType::Cheater,
	    LogLevel::Info,
	    wstos(std::format(
	        L"Possible cheating detected ({}) by {}({})({}) [{} {}]", stows(wscReason), wscCharacterName, wscAccountDir, wscAccountId, wscHostName, wscIp)));
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool AddKickLog(ClientId client, const std::string& wscReason)
{
	const wchar_t* wszCharname = (wchar_t*)Players.GetActiveCharacterName(client);
	if (!wszCharname)
		wszCharname = L"";

	CAccount* acc = Players.FindAccountFromClientID(client);
	std::wstring wscAccountDir = Hk::Client::GetAccountDirName(acc);

	AddLog(LogType::Kick,
	    LogLevel::Info,
	    wstos(std::format(L"Kick ({}): {}({})({})\n", stows(wscReason), wszCharname, wscAccountDir, Hk::Client::GetAccountID(acc).value_or(L"???"))));
	return true;
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool AddConnectLog(ClientId client, const std::string& wscReason)
{
	const wchar_t* wszCharname = (wchar_t*)Players.GetActiveCharacterName(client);
	if (!wszCharname)
		wszCharname = L"";

	CAccount* acc = Players.FindAccountFromClientID(client);
	std::wstring wscAccountDir = Hk::Client::GetAccountDirName(acc);

	AddLog(LogType::Connects,
	    LogLevel::Info,
	    wstos(std::format(L"Connect ({}): {}({})({})\n", stows(wscReason), wszCharname, wscAccountDir, Hk::Client::GetAccountID(acc).value_or(L"???"))));
	return true;
}
