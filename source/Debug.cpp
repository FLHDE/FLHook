#include "Global.hpp"

#define SPDLOG_USE_STD_FORMAT
#include "spdlog/spdlog.h"
#include "spdlog/async.h"
#include "spdlog/sinks/basic_file_sink.h"
#include <Tools/Detour.hpp>

using CreateIDType = uint (*)(const char*);
std::map<std::string, uint> DebugTools::hashMap;

std::shared_ptr<spdlog::logger> hashList = nullptr;
const auto detour = std::make_unique<FunctionDetour<CreateIDType>>(CreateID);

uint DebugTools::CreateIdDetour(const char* str)
{
	if (!str)
		return 0;

	detour->UnDetour();
	uint hash = CreateID(str);
	detour->Detour(CreateIdDetour);

	std::string fullStr = str;
	if (hashMap.contains(fullStr))
	{
		return hash;
	}

	hashMap[fullStr] = hash;
	if (hashList)
	{
		hashList->log(spdlog::level::debug, std::format("{}  {:#X}  {}", hash, hash, fullStr));
	}

	return hash;
}

void DebugTools::Init()
{
	if (!FLHookConfig::i()->general.debugMode)
	{
		return;
	}

	try
	{
		hashList = spdlog::basic_logger_mt<spdlog::async_factory>("flhook_hashmap", "logs/flhook_hashmap.log");
		spdlog::flush_on(spdlog::level::debug);
		hashList->set_level(spdlog::level::debug);
	}
	catch (const std::exception& ex)
	{
		// An unwritable logs directory must not stop the rest of FLHook from initialising.
		Console::ConWarn(std::format("Unable to open logs/flhook_hashmap.log for writing ({}). Hashes will not be logged.", ex.what()));
		hashList = nullptr;
		return;
	}

	detour->Detour(CreateIdDetour);
};