#include "Global.hpp"
#include "Diagnostics/Console.hpp"
#include "Helpers/Helpers.hpp"
#include "spdlog/async.h"
#include "spdlog/sinks/basic_file_sink.h"
#include "spdlog/sinks/msvc_sink.h"
#include "spdlog/spdlog.h"

#include <mutex>

std::shared_ptr<spdlog::logger> flhookLog = nullptr;
std::shared_ptr<spdlog::logger> cheaterLog = nullptr;
std::shared_ptr<spdlog::logger> kickLog = nullptr;
std::shared_ptr<spdlog::logger> connectsLog = nullptr;
std::shared_ptr<spdlog::logger> adminCommandsLog = nullptr;
std::shared_ptr<spdlog::logger> socketCommandsLog = nullptr;
std::shared_ptr<spdlog::logger> userCommandsLog = nullptr;
std::shared_ptr<spdlog::logger> performanceTimersLog = nullptr;
std::shared_ptr<spdlog::logger> flhookDebugLog = nullptr;
std::shared_ptr<spdlog::logger> windowsDebugLog = nullptr;

static std::mutex consoleLinesLock; // other threads also write to the console
static bool areLogsOpen = false;
static std::vector<std::pair<LogLevel, std::string>> waitingLines; // from before the logs were open
static std::unordered_map<std::string, mstime> lastTimes;          // when a line of the console was written to the log

namespace
{
	/**
	 * @brief Creates a folder with all folders above it, without ever throwing an exception.
	 * @param path The path of the folder.
	 * @return True if the folder exists now.
	 */
	bool EnsureDirectory(const std::filesystem::path& path)
	{
		std::error_code error;
		std::filesystem::create_directories(path, error);
		if (std::filesystem::exists(path))
			return true;

		Console::ConWarn(std::format("Unable to create the directory {} ({}).", path.string(), error.message()));
		return false;
	}

	/**
	 * @brief Opens a log file. FLHook is often installed somewhere the account running FLServer cannot write to, so a log file that cannot be opened is only
	 * reported.
	 * @param name The name of the log.
	 * @param fileName The path of the file.
	 * @return The log, or null if the file can't be opened.
	 */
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

	/**
	 * @brief Writes a line to a log, if there is one.
	 * @param logger The log, or null.
	 * @param level How important it is.
	 * @param text The line.
	 */
	void LogTo(const std::shared_ptr<spdlog::logger>& logger, spdlog::level::level_enum level, const std::string& text)
	{
		if (logger)
			logger->log(level, text);
	}
} // namespace

/** @brief Writes a warning or an error of the console to the log of FLHook. */
void WriteToLog(LogLevel level, const std::string& text)
{
	const std::scoped_lock guard(consoleLinesLock);
	if (!areLogsOpen)
	{
		waitingLines.emplace_back(level, text);
		return;
	}

	// Some problems are reported each time when something is tried again, which would fill the log
	constexpr mstime PAUSE = 60ull * 60 * 1000;
	constexpr size_t MAX_LINES = 1000;
	const mstime now = Hk::Time::GetUnixMiliseconds();
	if (const auto last = lastTimes.find(text); last != lastTimes.end() && now - last->second < PAUSE)
		return;
	if (lastTimes.size() >= MAX_LINES)
		lastTimes.clear();
	lastTimes[text] = now;

	LogTo(flhookLog, static_cast<spdlog::level::level_enum>(level), text);
}

/** @brief Writes what the console has said before the logs were open, for example about mistakes in the settings. */
static void WriteWaitingLines()
{
	std::vector<std::pair<LogLevel, std::string>> lines;
	{
		const std::scoped_lock guard(consoleLinesLock);
		areLogsOpen = true;
		lines.swap(waitingLines);
	}
	for (const auto& [level, text] : lines)
		WriteToLog(level, text);
}

/** @brief Opens the log files. */
bool InitLogs()
{
	bool allLogsOpened = EnsureDirectory("logs");

	flhookLog = CreateFileLogger("FLHook", "logs/FLHook.log");
	cheaterLog = CreateFileLogger("flhook_cheaters", "logs/flhook_cheaters.log");
	kickLog = CreateFileLogger("flhook_kicks", "logs/flhook_kicks.log");
	connectsLog = CreateFileLogger("flhook_connects", "logs/flhook_connects.log");
	adminCommandsLog = CreateFileLogger("flhook_admincmds", "logs/flhook_admincmds.log");
	socketCommandsLog = CreateFileLogger("flhook_socketcmds", "logs/flhook_socketcmds.log");
	userCommandsLog = CreateFileLogger("flhook_usercmds", "logs/flhook_usercmds.log");
	performanceTimersLog = CreateFileLogger("flhook_perftimers", "logs/flhook_perftimers.log");

	WriteWaitingLines();

	if (!flhookLog || !cheaterLog || !kickLog || !connectsLog || !adminCommandsLog || !socketCommandsLog || !userCommandsLog || !performanceTimersLog)
		allLogsOpened = false;

	try
	{
		spdlog::flush_on(spdlog::level::err);
		spdlog::flush_every(std::chrono::seconds(3));

		if (IsDebuggerPresent())
		{
			windowsDebugLog = spdlog::create_async<spdlog::sinks::msvc_sink_mt>("windows_debug");
			if (windowsDebugLog)
				windowsDebugLog->set_level(spdlog::level::debug);
		}
	}
	catch (const std::exception& ex)
	{
		Console::ConWarn(std::format("Unable to configure log flushing: {}", ex.what()));
	}

	if (FLHookConfig::GetConst()->general.debugMode)
	{
		char date[64];
		time_t now = time(nullptr);
		tm time;
		localtime_s(&time, &now);
		strftime(date, sizeof date, "%d.%m.%Y_%H.%M", &time);

		std::string debugLogPath = std::string("./logs/debug/FLHookDebug_") + date;
		debugLogPath += ".log";

		if (!EnsureDirectory("./logs/debug"))
		{
			allLogsOpened = false;
		}
		else
		{
			flhookDebugLog = CreateFileLogger("async_file_logger", debugLogPath);
			if (flhookDebugLog)
				flhookDebugLog->set_level(spdlog::level::debug);
			else
				allLogsOpened = false;
		}
	}

	return allLogsOpened;
}

/** @brief Checks whether anyone reads the debug messages. */
bool IsDebugLogUsed()
{
	return FLHookConfig::Get()->general.debugMode || flhookDebugLog || IsDebuggerPresent();
}

/**
 * @brief Finds the log for a type.
 * @param logType The type.
 * @return The log, or null.
 */
static const std::shared_ptr<spdlog::logger>& GetLogger(LogType logType)
{
	switch (logType)
	{
		case LogType::Cheater:
			return cheaterLog;
		case LogType::Kick:
			return kickLog;
		case LogType::Connects:
			return connectsLog;
		case LogType::AdminCmds:
			return adminCommandsLog;
		case LogType::UserLogCmds:
			return userCommandsLog;
		case LogType::SocketCmds:
			return socketCommandsLog;
		case LogType::PerfTimers:
			return performanceTimersLog;
		default:
			return flhookLog;
	}
}

/** @brief Writes a line to a log. */
void AddLog(LogType logType, LogLevel level, const std::string& text)
{
	if (logType == LogType::Normal)
		PrintToConsole(level, text, reinterpret_cast<void*>(&AddLog));

	LogTo(GetLogger(logType), static_cast<spdlog::level::level_enum>(level), text);

	if (level == LogLevel::Debug && flhookDebugLog)
	{
		flhookDebugLog->debug(text);
	}

	if (IsDebuggerPresent() && windowsDebugLog)
	{
		windowsDebugLog->debug(text);
	}

	if (level == LogLevel::Critical)
	{
		spdlog::shutdown();
	}
}

/** @brief Writes a player to the log of cheaters, tells everybody, and kicks the player. */
void HandleCheater(ClientId client, bool ban, const std::string& reason)
{
	AddCheaterLog(client, reason);

	if (reason[0] != '#' && Players.GetActiveCharacterName(client))
	{
		std::wstring character = ToWChar(Players.GetActiveCharacterName(client));
		Hk::Message::MsgU(std::format(L"Possible cheating detected: {}", character));
	}

	if (ban)
		Hk::Player::Ban(client, true);
	if (reason[0] != '#')
		Hk::Player::Kick(client);
}

/** @brief Writes a player to the log of cheaters. */
bool AddCheaterLog(const PlayerRef& player, const std::string& reason)
{
	ClientId client = Hk::Client::ExtractClientID(player);

	CAccount* account = Players.FindAccountFromClientID(client);
	std::wstring accountFolder = L"???";
	std::wstring accountId = L"???";
	if (account)
	{
		accountFolder = Hk::Client::GetAccountDirName(account);
		accountId = Hk::Client::GetAccountID(account).value_or(L"???");
	}

	std::wstring hostName = L"???";
	std::wstring ip = L"???";

	hostName = ClientInfo[client].hostName;
	ip = Hk::Admin::GetPlayerIP(client);

	const std::wstring characterName = Hk::Client::GetCharacterNameByID(client).value_or(L"???");

	AddLog(LogType::Cheater,
	    LogLevel::Info,
	    ToNarrow(std::format(L"Possible cheating detected ({}) by {}({})({}) [{} {}]", ToWide(reason), characterName, accountFolder, accountId, hostName, ip)));
	return true;
}

/** @brief Writes to the log that a player is being kicked. */
bool AddKickLog(ClientId client, const std::string& reason)
{
	const wchar_t* characterName = ToWChar(Players.GetActiveCharacterName(client));
	if (!characterName)
		characterName = L"";

	CAccount* account = Players.FindAccountFromClientID(client);
	std::wstring accountFolder = Hk::Client::GetAccountDirName(account);

	AddLog(LogType::Kick,
	    LogLevel::Info,
	    ToNarrow(std::format(L"Kick ({}): {}({})({})\n", ToWide(reason), characterName, accountFolder, Hk::Client::GetAccountID(account).value_or(L"???"))));
	return true;
}

/** @brief Writes to the log that a player has connected. */
bool AddConnectLog(ClientId client, const std::string& reason)
{
	const wchar_t* characterName = ToWChar(Players.GetActiveCharacterName(client));
	if (!characterName)
		characterName = L"";

	CAccount* account = Players.FindAccountFromClientID(client);
	std::wstring accountFolder = Hk::Client::GetAccountDirName(account);

	AddLog(LogType::Connects,
	    LogLevel::Info,
	    ToNarrow(std::format(L"Connect ({}): {}({})({})\n", ToWide(reason), characterName, accountFolder, Hk::Client::GetAccountID(account).value_or(L"???"))));
	return true;
}
