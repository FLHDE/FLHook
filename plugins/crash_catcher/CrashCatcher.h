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

	//! Changes the code of the game until the plugin is unloaded. This can be called again with other settings.
	void InstallPatches(const Config& config);
} // namespace Plugins::CrashCatcher
