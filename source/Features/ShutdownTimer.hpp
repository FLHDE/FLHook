#pragma once
#include "Global.hpp"

/**
 * @brief Shuts the server down, now, later, each day at the times in the settings, or when it needs too much memory or time. Until then, all players are warned
 * from time to time.
 */
namespace ShutdownTimer
{
	/** @brief Shuts the server down, after saving and kicking all players. */
	void ShutDownNow();

	/**
	 * @brief Starts the countdown until the server shuts down.
	 * @param minutes How long it is.
	 */
	void Start(uint minutes);

	/**
	 * @brief Stops the countdown.
	 * @return False if the server is not about to shut down.
	 */
	bool Cancel();

	/**
	 * @brief Finds how long it is until the server shuts down.
	 * @return The seconds, or nothing if it is not about to.
	 */
	std::optional<uint> GetSecondsLeft();

	/**
	 * @brief Finds how long it is until the server restarts, also if the players have not been warned yet.
	 * @return The seconds, or nothing if there are none.
	 */
	std::optional<uint> GetSecondsUntilRestart();

	/**
	 * @brief Describes a duration.
	 * @param seconds The duration.
	 * @return For example "5 minutes" or "3 hours 20 minutes".
	 */
	std::wstring DescribeTime(uint seconds);

	/** @brief Warns the players or shuts the server down when it is time. Has to be called regularly. */
	void Check();
} // namespace ShutdownTimer
