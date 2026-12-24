#pragma once
#include "Global.hpp"

// Shuts the server down, now or later. Until then, all players are warned from time to time.
namespace ShutdownTimer
{
	//! Saves and kicks all players first.
	void ShutDownNow();
	void Start(uint minutes);
	//! Returns false if the server is not about to shut down.
	bool Cancel();
	//! Returns nothing if the server is not about to shut down.
	std::optional<uint> GetSecondsLeft();
	//! Has to be called regularly.
	void Check();
} // namespace ShutdownTimer
