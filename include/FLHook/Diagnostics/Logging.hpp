#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <string>
#include <variant>

/** @brief How important a line in the log is. */
enum class LogLevel : int
{
	Trace,
	Debug,
	Info,
	Warn,
	Err,
	Critical
};

/** @brief Which log a line belongs to. */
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

/**
 * @brief Opens the log files.
 * @return True if all of them could be opened.
 */
DLL bool InitLogs();

/**
 * @brief Writes a line to a log.
 * @param logType Which log.
 * @param level How important it is. This decides the color in the console.
 * @param text The line.
 */
DLL void AddLog(LogType logType, LogLevel level, const std::string& text);

#ifdef FLHOOK
/**
 * @brief Checks whether anyone reads the debug messages. Use this if it takes time to put the message together.
 * @return True if that is the case.
 */
bool IsDebugLogUsed();
#endif

/**
 * @brief Writes a player to the log of cheaters, tells everybody, and kicks the player. If the reason starts with "#", it is only written to the log.
 * @param client The player.
 * @param ban Whether the player is banned too.
 * @param reason The reason.
 */
DLL void HandleCheater(ClientId client, bool ban, const std::string& reason);

/**
 * @brief Writes a player to the log of cheaters.
 * @param player The player, as client ID or name of the character.
 * @param reason The reason.
 * @return Always true.
 */
DLL bool AddCheaterLog(const PlayerRef& player, const std::string& reason);

/**
 * @brief Writes to the log that a player is being kicked.
 * @param client The player.
 * @param reason The reason.
 * @return Always true.
 */
DLL bool AddKickLog(ClientId client, const std::string& reason);

/**
 * @brief Writes to the log that a player has connected.
 * @param client The player.
 * @param reason The reason.
 * @return Always true.
 */
DLL bool AddConnectLog(ClientId client, const std::string& reason);

/** @brief Writes to the window of the server. */
class DLL Console
{
  public:
	/**
	 * @brief Writes a line to the console.
	 * @param text The line.
	 */
	static void ConPrint(const std::string& text);

	/**
	 * @brief Writes an error to the console and to FLHook.log. If it repeats, it is only in the log once an hour.
	 * @param text The line.
	 */
	static void ConErr(const std::string& text);

	/**
	 * @brief Writes a warning to the console and to FLHook.log. If it repeats, it is only in the log once an hour.
	 * @param text The line.
	 */
	static void ConWarn(const std::string& text);

	/**
	 * @brief Writes an information to the console.
	 * @param text The line.
	 */
	static void ConInfo(const std::string& text);

	/**
	 * @brief Writes a line to the console if the debug mode is on.
	 * @param text The line.
	 */
	static void ConDebug(const std::string& text);
};
