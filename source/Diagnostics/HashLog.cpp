#include "Diagnostics/HashLog.hpp"
#include "spdlog/spdlog.h"
#include "spdlog/async.h"
#include "spdlog/sinks/basic_file_sink.h"

namespace HashLog
{
	FunctionDetour<uint (*)(const char*)> createIdDetour(CreateID);

	static std::set<std::string> loggedTexts;
	static std::shared_ptr<spdlog::logger> logger;

	/** @brief Replaces CreateID of the game, and logs each text once with its hash. */
	uint CreateIdAndLog(const char* text)
	{
		if (!text)
			return 0;

		createIdDetour.UnDetour();
		const uint hash = CreateID(text);
		createIdDetour.Detour(CreateIdAndLog);

		if (loggedTexts.emplace(text).second)
			logger->log(spdlog::level::debug, std::format("{}  {:#X}  {}", hash, hash, text));

		return hash;
	}

	/** @brief Opens the log for hashes, which only exists in debug mode. */
	bool Open()
	{
		if (!FLHookConfig::GetConst()->general.debugMode)
			return false;

		try
		{
			logger = spdlog::basic_logger_mt<spdlog::async_factory>("flhook_hashmap", "logs/flhook_hashmap.log");
			spdlog::flush_on(spdlog::level::debug);
			logger->set_level(spdlog::level::debug);
			return true;
		}
		catch (const std::exception& ex)
		{
			// An unwritable logs directory must not stop the rest of FLHook from initialising.
			Console::ConWarn(std::format("Unable to open logs/flhook_hashmap.log for writing ({}). Hashes will not be logged.", ex.what()));
			return false;
		}
	}
} // namespace HashLog
