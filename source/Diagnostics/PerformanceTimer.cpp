#include "Diagnostics/PerformanceTimer.hpp"

/** @brief Prepares the measurement of a function. */
PerformanceTimer::PerformanceTimer(const std::string& function, uint warnAfter) : function(function), warnAfter(warnAfter)
{
}

/** @brief Starts to measure. */
void PerformanceTimer::Start()
{
	startTime = Hk::Time::GetUnixMiliseconds();
}

/** @brief Stops to measure, and writes to the log if it took long. */
uint PerformanceTimer::Stop()
{
	const auto duration = static_cast<uint>(Hk::Time::GetUnixMiliseconds() - startTime);

	if (FLHookConfig::Get()->general.logPerformanceTimers)
	{
		if (duration > longest && duration > warnAfter)
		{
			AddLog(LogType::PerfTimers, LogLevel::Info, std::format("Spent {} ms in {}, longest so far.", duration, function));
			longest = duration;
		}
		else if (duration > 100)
		{
			AddLog(LogType::PerfTimers, LogLevel::Info, std::format("Spent {} ms in {}", duration, function));
		}
	}
	return duration;
}
