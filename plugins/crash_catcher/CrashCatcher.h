#pragma once

#include <FLHook.hpp>

namespace Plugins::CrashCatcher
{

	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/crash_catcher.json"; }
		float npcVisibilityDistance = 6500.f;
		float npcPersistDistance = 6500.f;
		float npcSpawnDistance = 6500.f;
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returncode = ReturnCode::Default;

		bool bPatchInstalled = false;
		FARPROC fpOldTimingSeconds = nullptr;

		HMODULE hModServerAC {};
		HMODULE hEngBase {};
		HMODULE hModContentAC {};

		std::map<uint, mstime> mapSaveTimes;
	};

#define LOG_EXCEPTION_INTERNAL()                               \
	{                                                          \
		AddLogInternal("ERROR Exception in %s", __FUNCTION__); \
		AddExceptionInfoLog();                                 \
	};
} // namespace Plugins::CrashCatcher
