#include "Fixes/ReplacedFunctions.hpp"

namespace Fixes
{
	/** @brief Replaces Timing::seconds of the game. */
	double __cdecl GetSeconds(int64& ticks)
	{
		double seconds = Timing::seconds(ticks);
		if (seconds < 0 || seconds > 10.0)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Time delta invalid seconds={:.2f} ticks_delta={}", seconds, ticks));
			ticks = 1000000;
			seconds = Timing::seconds(ticks);
		}
		else if (seconds > 1.0)
			AddLog(LogType::Normal, LogLevel::Err, std::format("Time lag detected seconds={:.2f} ticks_delta={}", seconds, ticks));
		return seconds;
	}
} // namespace Fixes
