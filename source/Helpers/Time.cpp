#include "Global.hpp"

namespace Hk::Time
{
	uint GetUnixSeconds()
	{
		return static_cast<uint>(duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count());
	}
	mstime GetUnixMiliseconds()
	{
		return static_cast<mstime>(duration_cast<std::chrono::milliseconds>(std::chrono::system_clock::now().time_since_epoch()).count());
	}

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

std::wstring GetTimeString(bool bLocalTime)
{
	SYSTEMTIME st;
	if (bLocalTime)
		GetLocalTime(&st);
	else
		GetSystemTime(&st);

	return std::format(L"{:04}-{:02}-{:02} {:02}:{:02}:{:02} ", st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
}
