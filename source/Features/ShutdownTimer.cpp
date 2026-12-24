#include "Features/ShutdownTimer.hpp"

#include <Psapi.h>

namespace ShutdownTimer
{
	static mstime shutdownTime = 0; // 0 if the server is not about to shut down
	static uint nextWarning = 0;    // how many seconds are left then
	static bool isRestart = false;  // whether it is a restart, and not a shutdown by an admin
	static time_t lastRestart = 0;  // the last one that was announced, so that it does not start over after it has been canceled
	static mstime lastGoodTime = 0; // when the server was last seen within the limits, or 0 if it was not checked since the last countdown

	// When to warn the players, in seconds before the shutdown
	constexpr uint WARNINGS[] = {3600, 1800, 900, 600, 300, 120, 60, 30, 10};

	/**
	 * @brief Finds when the players are warned the next time.
	 * @param secondsLeft The seconds until the server shuts down.
	 * @return The seconds that are left then, or 0 if there is no other warning.
	 */
	static uint GetNextWarning(uint secondsLeft)
	{
		const auto* warning = std::ranges::find_if(WARNINGS, [secondsLeft](uint time) { return time < secondsLeft; });
		return warning == std::end(WARNINGS) ? 0 : *warning;
	}

	std::wstring DescribeTime(uint seconds)
	{
		const auto count = [](uint number, const wchar_t* unit) {
			return std::format(L"{} {}{}", number, unit, number == 1 ? L"" : L"s");
		};
		if (seconds < 60)
			return count(seconds, L"second");

		const uint minutes = (seconds + 30) / 60;
		if (minutes <= 60)
			return count(minutes, L"minute");
		return count(minutes / 60, L"hour") + (minutes % 60 ? L" " + count(minutes % 60, L"minute") : L"");
	}

	/**
	 * @brief Tells everyone how long it is until the server shuts down.
	 * @param secondsLeft The seconds until then.
	 */
	static void Warn(uint secondsLeft)
	{
		Hk::Message::MsgU(std::format(L"The server {} in {}.", isRestart ? L"restarts" : L"shuts down", DescribeTime(secondsLeft)));
		nextWarning = GetNextWarning(secondsLeft);
	}

	/**
	 * @brief Finds when the clock of the computer shows a time of day the next time.
	 * @param timeOfDay The time of day.
	 * @param after The moment from which on it counts.
	 * @return The moment.
	 */
	static time_t GetNext(const FLHookConfig::TimeOfDay& timeOfDay, time_t after)
	{
		tm day {};
		localtime_s(&day, &after);
		const auto onDay = [&day, &timeOfDay](int days) {
			tm time {};
			time.tm_year = day.tm_year;
			time.tm_mon = day.tm_mon;
			time.tm_mday = day.tm_mday + days;
			time.tm_hour = static_cast<int>(timeOfDay.hour);
			time.tm_min = static_cast<int>(timeOfDay.minute);
			time.tm_isdst = -1; // the function finds out whether it is summer time
			return mktime(&time);
		};
		const time_t today = onDay(0);
		return today > after ? today : onDay(1);
	}

	/**
	 * @brief Finds the next daily restart.
	 * @return The moment, or nothing if there are no daily restarts.
	 */
	static std::optional<time_t> GetNextRestart()
	{
		std::optional<time_t> next;
		for (const auto& timeOfDay : FLHookConfig::c()->restarts.times)
		{
			const time_t time = GetNext(timeOfDay, std::max(::time(nullptr), lastRestart));
			if (!next || time < *next)
				next = time;
		}
		return next;
	}

	void ShutDownNow()
	{
		shutdownTime = 0;

		for (const ClientId client : Hk::Client::GetClients())
		{
			Hk::Player::SaveChar(client);
			Hk::Player::Kick(client);
		}

		PostMessageA(GetFLServerHwnd(), WM_CLOSE, 0, 0);
	}

	void Start(uint minutes)
	{
		shutdownTime = Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(minutes) * 60'000;
		isRestart = false;
		Warn(minutes * 60);
	}

	bool Cancel()
	{
		if (!shutdownTime)
			return false;

		shutdownTime = 0;
		lastGoodTime = 0;
		Hk::Message::MsgU(std::format(L"The server does not {} after all.", isRestart ? L"restart" : L"shut down"));
		return true;
	}

	std::optional<uint> GetSecondsLeft()
	{
		if (!shutdownTime)
			return std::nullopt;

		const auto time = Hk::Time::GetUnixMiliseconds();
		return shutdownTime > time ? static_cast<uint>((shutdownTime - time + 999) / 1000) : 0;
	}

	std::optional<uint> GetSecondsUntilRestart()
	{
		if (shutdownTime && isRestart)
			return GetSecondsLeft();
		if (const auto next = GetNextRestart())
			return static_cast<uint>(*next - time(nullptr));
		return std::nullopt;
	}

	/**
	 * @brief Starts the countdown until a restart.
	 * @param time When the server restarts.
	 */
	static void StartRestart(mstime time)
	{
		shutdownTime = time;
		isRestart = true;
		Warn(*GetSecondsLeft());
	}

	/** @brief Starts the countdown if the server has needed too much memory or time for a while. */
	static void CheckLimits()
	{
		constexpr mstime PATIENCE = 60'000; // so that a short peak does not matter
		constexpr mstime COUNTDOWN = 60'000;

		const auto& limits = FLHookConfig::c()->restarts;
		const auto time = Hk::Time::GetUnixMiliseconds();
		const uint load = CoreGlobals::c()->serverLoadInMs;
		PROCESS_MEMORY_COUNTERS counters {};
		GetProcessMemoryInfo(GetCurrentProcess(), &counters, sizeof(counters));
		const uint memory = counters.WorkingSetSize / (1024 * 1024);

		const bool isTooBig = limits.maximumMemory && memory > limits.maximumMemory;
		const bool isTooSlow = limits.maximumLoad && load > limits.maximumLoad;
		if ((!isTooBig && !isTooSlow) || !lastGoodTime)
			lastGoodTime = time;
		if (time - lastGoodTime < PATIENCE)
			return;

		lastGoodTime = 0;
		const auto reason = isTooBig ? std::format("it uses {} MB of memory, and the limit is {} MB", memory, limits.maximumMemory)
		                             : std::format("its load is {} ms, and the limit is {} ms", load, limits.maximumLoad);
		Console::ConWarn(std::format("The server restarts because {}.", reason));
		AddLog(LogType::Normal, LogLevel::Warn, std::format("The server restarts because {}.", reason));
		StartRestart(time + COUNTDOWN);
	}

	/** @brief Starts the countdown if it is time for one of the daily restarts. */
	static void CheckRestart()
	{
		const auto next = GetNextRestart();
		if (!next)
			return;
		const time_t secondsLeft = *next - time(nullptr);
		if (secondsLeft > static_cast<time_t>(FLHookConfig::c()->restarts.warningTime) * 60)
			return;

		lastRestart = *next;
		StartRestart(static_cast<mstime>(*next) * 1000);
	}

	void Check()
	{
		const auto secondsLeft = GetSecondsLeft();
		if (!secondsLeft)
		{
			CheckRestart();
			if (!shutdownTime)
				CheckLimits();
			return;
		}

		if (*secondsLeft == 0)
			ShutDownNow();
		else if (*secondsLeft <= nextWarning)
			Warn(*secondsLeft);
	}
} // namespace ShutdownTimer
