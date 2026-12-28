#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	void __cdecl UpdateTime(double interval)
	{
		CallPluginsBefore(HookedCall::IEngine__UpdateTime, interval);

		Timing::UpdateGlobalTime(interval);

		CallPluginsAfter(HookedCall::IEngine__UpdateTime, interval);
	}

	static uint lastTicks = 0;

	void __stdcall ElapseTime(float interval)
	{
		CallPluginsBefore(HookedCall::IEngine__ElapseTime, interval);

		Server.ElapseTime(interval);

		CallPluginsAfter(HookedCall::IEngine__ElapseTime, interval);

		// If the server has nothing to do, missiles don't fly smoothly. So each update takes at least 5 milliseconds.
		uint load = GetTickCount() - lastTicks;
		if (load < 5)
		{
			uint fakeLoad = 5 - load;
			Sleep(fakeLoad);
		}
		lastTicks = GetTickCount();
	}
} // namespace IEngineHook
