#pragma once
#include "Global.hpp"

//! Writes to the log when something takes long, if the setting logPerformanceTimers is on.
class PerformanceTimer
{
  public:
	//! It is only written if it takes longer than this number of milliseconds.
	PerformanceTimer(const std::string& function, uint warnAfter);
	void start();
	uint stop();

  private:
	mstime startTime = 0;
	uint longest = 0;
	std::string function;
	uint warnAfter;
};
