#include "Global.hpp"

namespace Hk::Time
{
	/** @brief The current time. */
	uint GetUnixSeconds()
	{
		return static_cast<uint>(duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
	}
	/** @brief The current time. */
	mstime GetUnixMiliseconds()
	{
		return static_cast<mstime>(duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
	}

	/** @brief Finds how long the server has been running. */
	uint GetUptimeInSeconds()
	{
		FILETIME created;
		FILETIME now;
		FILETIME unused;
		GetProcessTimes(GetCurrentProcess(), &created, &unused, &unused, &unused);
		GetSystemTimeAsFileTime(&now);

		const auto toNumber = [](const FILETIME& time) {
			return static_cast<uint64>(time.dwHighDateTime) << 32 | time.dwLowDateTime;
		};
		return static_cast<uint>((toNumber(now) - toNumber(created)) / 10'000'000);
	}
} // namespace Hk::Time

/** @brief Writes the current time as a text. */
std::wstring GetTimeString(bool localTime)
{
	SYSTEMTIME time;
	if (localTime)
		GetLocalTime(&time);
	else
		GetSystemTime(&time);

	return std::format(L"{:04}-{:02}-{:02} {:02}:{:02}:{:02} ", time.wYear, time.wMonth, time.wDay, time.wHour, time.wMinute, time.wSecond);
}
