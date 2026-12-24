#pragma once

#include <Windows.h>

#include <string>

/**
 * @brief Shows FLWatcher that the server still runs. FLHook sets an event of Windows once a second, on the thread of the game. If that thread hangs, the
 * event stays unset, and FLWatcher starts the server again.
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

	/** @brief Sets the event. Has to be called regularly. */
	void Send();
} // namespace Heartbeat
