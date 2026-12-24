#pragma once

#include "Global.hpp"

// The tests use the real server of the game. Only what DALib.dll does for it, the connections to the players, is replaced.

namespace FakeNetwork
{
	using Packet = std::vector<std::byte>;

	void Install();

	//! Somebody connects to the server. Returns their client ID.
	uint Connect();

	void Disconnect(uint client);

	//! What the server has sent to a player since the last time.
	std::vector<Packet> TakePackets(uint client);
} // namespace FakeNetwork
