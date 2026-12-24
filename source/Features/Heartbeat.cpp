#include "Features/Heartbeat.hpp"

namespace Heartbeat
{
	void Send()
	{
		// Whoever waits for the event resets it that way
		static const HANDLE event = CreateEventA(nullptr, FALSE, FALSE, GetName(GetCurrentProcessId()).c_str());
		if (event)
			SetEvent(event);
	}
} // namespace Heartbeat
