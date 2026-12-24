#pragma once
#include "Global.hpp"

// Shuts the server down, now, later, or each day at the times in the settings. Until then, all players are warned from time to time.
namespace ShutdownTimer
{
	//! Saves and kicks all players first.
	void ShutDownNow();
	void Start(uint minutes);
	//! Returns false if the server is not about to shut down.
	bool Cancel();
	//! Returns nothing if the server is not about to shut down.
	std::optional<uint> GetSecondsLeft();
	//! How long it is until the next daily restart, also if the players have not been warned yet. Returns nothing if there are none.
	std::optional<uint> GetSecondsUntilRestart();
	//! For example "5 minutes" or "3 hours 20 minutes"
	std::wstring DescribeTime(uint seconds);
	//! Has to be called regularly.
	void Check();
} // namespace ShutdownTimer
