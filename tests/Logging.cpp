#include "Test.hpp"
#include "spdlog/spdlog.h"

/**
 * @brief Counts the lines of FLHook.log that end with a text, after everything that waits has been written.
 * @param text The text.
 * @return The number of lines.
 */
static auto CountInLog(const std::string& text)
{
	// The log is written on another thread, so wait for a line that comes after everything else
	static int count = 0;
	const auto last = std::format("End of test {}", ++count);
	AddLog(LogType::Normal, LogLevel::Err, last); // errors are written at once
	std::vector<std::string> lines;
	for (int i = 0; i < 200 && (lines.empty() || !lines.back().ends_with(last)); i++)
	{
		Sleep(10);
		lines.clear();
		std::ifstream file("logs/FLHook.log");
		for (std::string line; std::getline(file, line);)
			lines.push_back(line);
	}
	REQUIRE_FALSE(lines.empty());
	REQUIRE(lines.back().ends_with(last));
	return std::ranges::count_if(lines, [&text](const std::string& line) { return line.ends_with(text); });
}

TEST_CASE("Warnings and errors of the console are in the log")
{
	Console::ConWarn("The coffee is cold.");
	Console::ConErr("The coffee is gone.");
	Console::ConInfo("The coffee is ready.");
	CHECK(CountInLog("[warning] The coffee is cold.") == 1);
	CHECK(CountInLog("[error] The coffee is gone.") == 1);
	CHECK(CountInLog("The coffee is ready.") == 0);
}

TEST_CASE("What AddLog writes is only once in the log and on the console")
{
	TakeConsole();
	AddLog(LogType::Normal, LogLevel::Warn, "The tea is cold.");
	CHECK(std::ranges::count_if(TakeConsole(), [](const std::string& line) { return line.ends_with("WARN: The tea is cold."); }) == 1);
	CHECK(CountInLog("The tea is cold.") == 1);
}

TEST_CASE("A warning of the console that repeats is only in the log once an hour")
{
	for (int i = 0; i < 5; i++)
		Console::ConWarn("The milk is empty.");
	CHECK(CountInLog("The milk is empty.") == 1);

	SkipTime(60 * 60 + 1);
	Console::ConWarn("The milk is empty.");
	CHECK(CountInLog("The milk is empty.") == 2);
}

TEST_CASE("Mistakes in the settings of FLHook are in the log, although it is opened after they are read")
{
	CHECK(CountInLog("[warning] FLHook.json has settings that don't exist, so they are removed: general.nonsense") == 1); // from tests/Main.cpp
}
