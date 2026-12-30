#include "Global.hpp"

#include "Features/Heartbeat.hpp"

namespace Heartbeat
{
	static std::optional<bool> isWatched; // unknown until the first heartbeat

	/** @brief Sets the event, and warns the admin if there is none. */
	void Send()
	{
		// The event only exists as long as FLWatcher runs. It is not kept open here, because it would still exist after that.
		const HANDLE event = OpenEventA(EVENT_MODIFY_STATE, FALSE, GetName(GetCurrentProcessId()).c_str());
		if (event)
		{
			SetEvent(event);
			CloseHandle(event);
		}

		const bool wasUnwatched = isWatched == false;
		isWatched = event != nullptr;
		if (!*isWatched && !wasUnwatched)
			AddLog(LogType::Normal,
			    LogLevel::Warn,
			    "FLWatcher is not running, so nothing starts the server again if it crashes or hangs. There are no daily restarts either.");
		else if (*isWatched && wasUnwatched)
			AddLog(LogType::Normal, LogLevel::Info, "FLWatcher is running now.");
	}

	/** @brief Finds out whether FLWatcher watches the server, and would start it again. */
	bool IsWatched()
	{
		return isWatched.value_or(true);
	}
} // namespace Heartbeat
