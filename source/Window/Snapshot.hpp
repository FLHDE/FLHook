#pragma once
#include "Global.hpp"

namespace Window
{
	//! A copy of what the window shows about the server
	struct Snapshot
	{
		uint loadInMs = 0;
		uint playerCount = 0;
		uint maxPlayers = 0;
		bool npcsDisabled = false;
		uint uptimeInSeconds = 0;
	};

	//! Only for the thread of the game
	std::shared_ptr<const Snapshot> TakeSnapshot();
} // namespace Window
