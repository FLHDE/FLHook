#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <chrono>
#include <string>

inline std::chrono::sys_time<std::chrono::seconds> UnixToSysTime(int64 time)
{
	return std::chrono::sys_time<std::chrono::seconds> {std::chrono::seconds {time}};
}

DLL std::wstring GetTimeString(bool bLocalTime);

namespace Hk::Time
{
	DLL uint GetUnixSeconds();
	DLL mstime GetUnixMiliseconds();
	//! How long the server has been running
	DLL uint GetUptimeInSeconds();

	template<typename T>
	std::chrono::microseconds ToMicroseconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::microseconds>(duration);
	}

	template<typename T>
	std::chrono::milliseconds ToMilliseconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(duration);
	}

	template<typename T>
	std::chrono::seconds ToSeconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::seconds>(duration);
	}

	template<typename T>
	std::chrono::minutes ToMinutes(T duration)
	{
		return std::chrono::duration_cast<std::chrono::minutes>(duration);
	}

	template<typename T>
	std::chrono::hours ToHours(T duration)
	{
		return std::chrono::duration_cast<std::chrono::hours>(duration);
	}

	template<typename T>
	std::chrono::nanoseconds ToNanoseconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
	}
} // namespace Hk::Time
