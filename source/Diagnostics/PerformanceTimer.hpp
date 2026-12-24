#pragma once
#include "Global.hpp"

/** @brief Writes to the log when something takes long, if the setting logPerformanceTimers is on. */
class PerformanceTimer
{
  public:
	/**
	 * @brief Prepares the measurement of a function.
	 * @param function The name for the log.
	 * @param warnAfter It is only written to the log as the longest time if it takes longer than this number of milliseconds.
	 */
	PerformanceTimer(const std::string& function, uint warnAfter);

	/** @brief Starts to measure. */
	void start();

	/**
	 * @brief Stops to measure, and writes to the log if it took long.
	 * @return The time in milliseconds.
	 */
	uint stop();

  private:
	mstime startTime = 0;
	uint longest = 0;
	std::string function;
	uint warnAfter;
};
