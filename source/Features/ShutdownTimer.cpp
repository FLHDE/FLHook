#include "Features/ShutdownTimer.hpp"
#include "Features/Heartbeat.hpp"

#include <Psapi.h>

namespace ShutdownTimer
{
	/** @brief What the players are told during a countdown. */
	struct Warning
	{
		uint secondsLeft = 0; // until the server shuts down
		std::wstring text;
	};

	static mstime shutdownTime = 0;       // 0 if the server is not about to shut down
	static std::vector<Warning> warnings; // those that are still to come in this countdown, the next one at the end
	static bool isRestart = false;        // whether it is a restart, and not a shutdown by an admin
	static time_t lastRestart = 0;        // the last one whose countdown has started, so that it does not start over after it has been canceled
	static mstime lastGoodTime = 0;       // when the server was last seen within the limits, or 0 if it was not checked since the last countdown

	/**
	 * @brief Finds when players are told something about a restart.
	 * @param warning The warning in the settings.
	 * @return The seconds before the restart.
	 */
	static uint GetSeconds(const FLHookConfig::RestartWarning& warning)
	{
		return static_cast<uint>(std::lround(warning.minutes * 60));
	}

	/** @brief Describes a duration. */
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
	 * @brief Tells everyone what is planned for this moment of the countdown.
	 * @param secondsLeft The seconds until the server shuts down.
	 * @return False if nothing is.
	 */
	static bool Warn(uint secondsLeft)
	{
		constexpr uint LATE = 15; // Someone may have written a time into the text, so it would be wrong much later

		std::wstring text;
		for (; !warnings.empty() && warnings.back().secondsLeft >= secondsLeft; warnings.pop_back())
		{
			if (warnings.back().secondsLeft < secondsLeft + LATE)
				text = warnings.back().text;
		}
		if (text.empty())
			return false;

		Hk::Message::MsgU(ReplaceStr(text, L"%time", DescribeTime(secondsLeft)));
		return true;
	}

	/**
	 * @brief Tells everyone how long it is until the server shuts down, even if no warning is planned for this moment.
	 * @param secondsLeft The seconds until then.
	 */
	static void Announce(uint secondsLeft)
	{
		if (!Warn(secondsLeft))
			Hk::Message::MsgU(std::format(L"The server {} in {}.", isRestart ? L"restarts" : L"shuts down", DescribeTime(secondsLeft)));
	}

	/**
	 * @brief The time now, in the form that the functions for local time need.
	 * @return The time in seconds.
	 */
	static time_t GetNow()
	{
		return static_cast<time_t>(Hk::Time::GetUnixMiliseconds() / 1000);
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
	 * @return The moment, or nothing if there are no daily restarts. Without FLWatcher there are none, because the server would stay closed.
	 */
	static std::optional<time_t> GetNextRestart()
	{
		if (!Heartbeat::IsWatched())
			return {};

		std::optional<time_t> next;
		for (const auto& timeOfDay : FLHookConfig::GetConst()->restarts.times)
		{
			const time_t time = GetNext(timeOfDay, std::max(GetNow(), lastRestart));
			if (!next || time < *next)
				next = time;
		}
		return next;
	}

	/** @brief Shuts the server down, after saving and kicking all players. */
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

	/** @brief Starts the countdown until the server shuts down. */
	void Start(uint minutes)
	{
		shutdownTime = Hk::Time::GetUnixMiliseconds() + static_cast<mstime>(minutes) * 60'000;
		isRestart = false;
		warnings.clear();
		for (const uint seconds : {10, 30, 60, 120, 300, 600, 900, 1800, 3600})
			warnings.emplace_back(seconds, L"The server shuts down in %time.");
		Announce(minutes * 60);
	}

	/** @brief Stops the countdown. */
	bool Cancel()
	{
		if (!shutdownTime)
			return false;

		shutdownTime = 0;
		lastGoodTime = 0;
		Hk::Message::MsgU(std::format(L"The server does not {} after all.", isRestart ? L"restart" : L"shut down"));
		return true;
	}

	/** @brief Finds how long it is until the server shuts down. */
	std::optional<uint> GetSecondsLeft()
	{
		if (!shutdownTime)
			return std::nullopt;

		const auto time = Hk::Time::GetUnixMiliseconds();
		return shutdownTime > time ? static_cast<uint>((shutdownTime - time + 999) / 1000) : 0;
	}

	/** @brief Finds how long it is until the server restarts, also if the players have not been warned yet. */
	std::optional<uint> GetSecondsUntilRestart()
	{
		if (shutdownTime && isRestart)
			return GetSecondsLeft();
		if (const auto next = GetNextRestart())
			return static_cast<uint>(*next - GetNow());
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
		warnings.clear();
		for (const auto& warning : FLHookConfig::GetConst()->restarts.warnings)
			warnings.emplace_back(GetSeconds(warning), warning.message);
		std::ranges::sort(warnings, {}, &Warning::secondsLeft);
	}

	/** @brief Starts the countdown if the server has needed too much memory or time for a while. */
	static void CheckLimits()
	{
		constexpr mstime PATIENCE = 60'000; // so that a short peak does not matter
		constexpr mstime COUNTDOWN = 60'000;

		const auto& limits = FLHookConfig::GetConst()->restarts;
		const auto time = Hk::Time::GetUnixMiliseconds();
		const uint load = CoreGlobals::GetConst()->serverLoadInMs;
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
		Announce(*GetSecondsLeft());
	}

	/** @brief Starts the countdown if it is time for one of the daily restarts. */
	static void CheckRestart()
	{
		const auto next = GetNextRestart();
		if (!next)
			return;

		uint countdown = 10; // if there are no warnings
		for (const auto& warning : FLHookConfig::GetConst()->restarts.warnings)
			countdown = std::max(countdown, GetSeconds(warning));
		const time_t secondsLeft = *next - GetNow();
		if (secondsLeft > countdown)
			return;

		lastRestart = *next;
		StartRestart(static_cast<mstime>(*next) * 1000);
		Warn(static_cast<uint>(secondsLeft));
	}

	/** @brief Warns the players or shuts the server down when it is time. */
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
		else
			Warn(*secondsLeft);
	}
} // namespace ShutdownTimer
