#pragma once

#include <Windows.h>

#include <chrono>
#include <filesystem>
#include <string>

/** @brief Starts FLServer.exe, and finds out when it has to be started again. FLHook tells whether it still runs, see Heartbeat.hpp. */
namespace Watcher
{
	/** @brief Why a server does not run any more. */
	enum class End
	{
		NotStarted, // there was none
		Closed,     // it has ended by itself, for example because of a crash or a daily restart
		NotReady,   // it took too long to start
		Hung        // it no longer answered
	};

	/** @brief How long a server may be silent, in milliseconds. */
	struct Limits
	{
		DWORD start = 5 * 60 * 1000; // until it is ready
		DWORD silence = 60 * 1000;   // after that
	};

	/**
	 * @brief Opens the file that Log writes to. Only one program can have it open, so there is never more than one watcher for a server.
	 * @param file The file. Its folder is created if there is none.
	 * @return False if that is not possible.
	 */
	bool OpenLog(const std::filesystem::path& file);

	/**
	 * @brief Writes a line with the time to the console and the log.
	 * @param text The line.
	 */
	void Log(const std::string& text);

	/**
	 * @brief Adds FLHook.dll to the libraries that the server loads, if it isn't in dacomsrv.ini yet. Whoever has switched it off there with a ; keeps that.
	 * @param folder The folder of the server.
	 * @return True if the server loads FLHook.dll now.
	 */
	bool AddFLHook(const std::filesystem::path& folder);

	/**
	 * @brief Starts a server, or takes over the one that already runs, and waits until it has ended. One that hangs is ended.
	 * @param server The complete path of FLServer.exe.
	 * @param arguments What it is started with.
	 * @param limits How long it may be silent.
	 * @return How it has ended.
	 */
	End Watch(const std::filesystem::path& server, const std::wstring& arguments, const Limits& limits = {});

	/**
	 * @brief Finds how long to wait before the server is started again. If it keeps ending soon after the start, the pauses get longer.
	 * @param lastPause The pause before the last start, or 0 if there was none.
	 * @param runtime How long the server has run since then.
	 * @return The next pause.
	 */
	std::chrono::seconds GetPause(std::chrono::seconds lastPause, std::chrono::seconds runtime);
} // namespace Watcher
