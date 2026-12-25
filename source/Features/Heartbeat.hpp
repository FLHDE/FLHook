#pragma once

#include <Windows.h>

#include <string>

/**
 * @brief Shows FLWatcher that the server still runs. FLWatcher creates an event of Windows, and FLHook sets it every 10 seconds, on the thread of the game. If
 * that thread hangs, the event stays unset, and FLWatcher starts the server again.
 */
namespace Heartbeat
{
	/**
	 * @brief Finds the name of the event, which both programs have to know.
	 * @param server The process of FLServer.exe.
	 * @return The name.
	 */
	inline std::string GetName(DWORD server)
	{
		return "FLHook is alive " + std::to_string(server);
	}

	/** @brief Sets the event, and warns the admin if there is none. Has to be called regularly. */
	void Send();

	/**
	 * @brief Finds out whether FLWatcher watches the server, and would start it again.
	 * @return True if that is the case.
	 */
	bool IsWatched();
} // namespace Heartbeat
