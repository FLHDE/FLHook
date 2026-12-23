#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	void __cdecl UpdateTime(double interval)
	{
		CallPluginsBefore(HookedCall::IEngine__UpdateTime, interval);

		Timing::UpdateGlobalTime(interval);

		CallPluginsAfter(HookedCall::IEngine__UpdateTime, interval);
	}

	static uint g_LastTicks = 0;

	void __stdcall ElapseTime(float interval)
	{
		CallPluginsBefore(HookedCall::IEngine__ElapseTime, interval);

		Server.ElapseTime(interval);

		CallPluginsAfter(HookedCall::IEngine__ElapseTime, interval);

		// low server load missile jitter bug fix
		uint curLoad = GetTickCount() - g_LastTicks;
		if (curLoad < 5)
		{
			uint fakeLoad = 5 - curLoad;
			Sleep(fakeLoad);
		}
		g_LastTicks = GetTickCount();
	}
} // namespace IEngineHook
