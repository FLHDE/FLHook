#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	/** @brief Replaces the function that moves the clock of the game. */
	void __cdecl UpdateTime(double interval)
	{
		CallPluginsBefore(HookedCall::IEngine__UpdateTime, interval);

		Timing::UpdateGlobalTime(interval);

		CallPluginsAfter(HookedCall::IEngine__UpdateTime, interval);
	}

	static uint lastTicks = 0;

	/** @brief Replaces the function that lets the server do its work. */
	void __stdcall ElapseTime(float interval)
	{
		CallPluginsBefore(HookedCall::IEngine__ElapseTime, interval);

		Server.ElapseTime(interval);

		CallPluginsAfter(HookedCall::IEngine__ElapseTime, interval);

		// If the server has nothing to do, missiles don't fly smoothly. So each update takes at least 5 milliseconds.
		if (const uint load = GetTickCount() - lastTicks; load < 5)
			Sleep(5 - load);
		lastTicks = GetTickCount();
	}
} // namespace IEngineHook
