#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/Types.hpp>

#include <chrono>
#include <string>

/**
 * @brief Converts a time.
 * @param time The seconds since 1970.
 * @return The same time for std::format.
 */
inline std::chrono::sys_time<std::chrono::seconds> UnixToSysTime(int64 time)
{
	return std::chrono::sys_time<std::chrono::seconds> {std::chrono::seconds {time}};
}

/**
 * @brief Writes the current time as a text.
 * @param bLocalTime Whether it is the local time, and not UTC.
 * @return The date and the time, with a space at the end.
 */
DLL std::wstring GetTimeString(bool bLocalTime);

namespace Hk::Time
{
	/**
	 * @brief The current time.
	 * @return The seconds since 1970.
	 */
	DLL uint GetUnixSeconds();

	/**
	 * @brief The current time.
	 * @return The milliseconds since 1970.
	 */
	DLL mstime GetUnixMiliseconds();

	/**
	 * @brief Finds how long the server has been running.
	 * @return The time in seconds.
	 */
	DLL uint GetUptimeInSeconds();

	/**
	 * @brief Converts a duration to microseconds.
	 * @param duration The duration.
	 * @return The same duration. Fractions are cut off.
	 */
	template<typename T>
	std::chrono::microseconds ToMicroseconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::microseconds>(duration);
	}

	/**
	 * @brief Converts a duration to milliseconds.
	 * @param duration The duration.
	 * @return The same duration. Fractions are cut off.
	 */
	template<typename T>
	std::chrono::milliseconds ToMilliseconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::milliseconds>(duration);
	}

	/**
	 * @brief Converts a duration to seconds.
	 * @param duration The duration.
	 * @return The same duration. Fractions are cut off.
	 */
	template<typename T>
	std::chrono::seconds ToSeconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::seconds>(duration);
	}

	/**
	 * @brief Converts a duration to minutes.
	 * @param duration The duration.
	 * @return The same duration. Fractions are cut off.
	 */
	template<typename T>
	std::chrono::minutes ToMinutes(T duration)
	{
		return std::chrono::duration_cast<std::chrono::minutes>(duration);
	}

	/**
	 * @brief Converts a duration to hours.
	 * @param duration The duration.
	 * @return The same duration. Fractions are cut off.
	 */
	template<typename T>
	std::chrono::hours ToHours(T duration)
	{
		return std::chrono::duration_cast<std::chrono::hours>(duration);
	}

	/**
	 * @brief Converts a duration to nanoseconds.
	 * @param duration The duration.
	 * @return The same duration. Fractions are cut off.
	 */
	template<typename T>
	std::chrono::nanoseconds ToNanoseconds(T duration)
	{
		return std::chrono::duration_cast<std::chrono::nanoseconds>(duration);
	}
} // namespace Hk::Time
