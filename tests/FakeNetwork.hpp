#pragma once

#include "Global.hpp"

// The tests use the real server of the game. Only what DALib.dll does for it, the connections to the players, is replaced.

namespace FakeNetwork
{
	using Packet = std::vector<std::byte>;

	/** @brief Replaces the functions of the game that use the network. Has to be called before the server is started. */
	void Install();

	/**
	 * @brief Connects somebody to the server.
	 * @return Their client ID.
	 */
	uint Connect();

	/**
	 * @brief Closes a connection, if the player was not kicked before.
	 * @param client The player.
	 */
	void Disconnect(uint client);

	/**
	 * @brief Finds what the server gets to know about the connection of a player. Tests can change it.
	 * @param client The player.
	 * @return The values, for example the ping.
	 */
	DPN_CONNECTION_INFO& GetConnection(uint client);

	/**
	 * @brief Finds what the server has sent to a player since the last time.
	 * @param client The player.
	 * @return The packets.
	 */
	std::vector<Packet> TakePackets(uint client);
} // namespace FakeNetwork
