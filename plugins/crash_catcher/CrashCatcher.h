#pragma once

#include <FLHook.hpp>

namespace Plugins::CrashCatcher
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/crash_catcher.json"; }

		float npcVisibilityDistance = 6500.f;
		SETTING(npcVisibilityDistance, "From how far away NPCs can be seen, in metres. 0 leaves it as it is in the game.");

		float npcPersistDistance = 6500.f;
		SETTING(npcPersistDistance, "How far away NPCs disappear, in metres. 0 leaves it as it is in the game.");

		float npcSpawnDistance = 6500.f;
		SETTING(npcSpawnDistance, "How far away NPCs appear, in metres. 0 leaves it as it is in the game.");
	};

	/**
	 * @brief Changes the code of the game until the plugin is unloaded. This can be called again with other settings.
	 * @param config The settings.
	 */
	void InstallPatches(const Config& config);
} // namespace Plugins::CrashCatcher
