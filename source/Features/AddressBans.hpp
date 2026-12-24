#pragma once
#include "Global.hpp"

/** @brief Kicks the players whose address or host name is banned in the settings. */
namespace AddressBans
{
	/** @brief Starts the thread that looks up the host names. This can take seconds, so the server doesn't wait for it. */
	void Start();

	/** @brief Stops the thread that looks up the host names. */
	void Stop();

	/**
	 * @brief Checks the address of a player who has just logged in, and has the host name looked up.
	 * @param client The player.
	 * @param address The IP address.
	 */
	void CheckAddress(ClientId client, const std::wstring& address);

	/** @brief Timer: checks the host names that have been found. */
	void CheckHostNames();
} // namespace AddressBans
