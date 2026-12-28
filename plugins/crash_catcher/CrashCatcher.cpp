#include "CrashCatcher.hpp"

namespace Plugins::CrashCatcher
{
	static ReturnCode returnCode = ReturnCode::Default;

	// When the characters are saved who have moved cargo, so that nobody has it twice after a crash
	static std::map<uint, mstime> saveTimes;

	/**
	 * @brief Remembers to save a character in one minute.
	 * @param client The player.
	 */
	static void SaveSoon(ClientId client)
	{
		saveTimes.try_emplace(client, Hk::Time::GetUnixMiliseconds() + 60000);
	}

	/**
	 * @brief Called when a player picks up something in space.
	 * @param client The player.
	 * @param objects What it is.
	 */
	void TractorObjects(ClientId& client, [[maybe_unused]] const XTractorObjects& objects)
	{
		SaveSoon(client);
	}

	/**
	 * @brief Called when a player drops cargo.
	 * @param client The player.
	 * @param cargo The cargo.
	 */
	void JettisonCargo(ClientId& client, [[maybe_unused]] const XJettisonCargo& cargo)
	{
		SaveSoon(client);
	}

	/** @brief Saves the characters whose time has come. Is called regularly. */
	static void SaveCharacters()
	{
		std::erase_if(saveTimes, [now = Hk::Time::GetUnixMiliseconds()](const auto& save) {
			const auto& [client, time] = save;
			if (now <= time)
				return false;

			if (Hk::Client::IsValidClientID(client) && !Hk::Client::IsInCharSelectMenu(client))
				Hk::Player::SaveChar(client);
			return true;
		});
	}

	const std::vector<Timer> timers = {{SaveCharacters, 1}};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		InstallPatches(Serializer::JsonToObject<Config>());
	}
} // namespace Plugins::CrashCatcher

using namespace Plugins::CrashCatcher;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Crash Catcher");
	info->SetShortName("crash_catcher");
	info->SetDescription("Prevents known crashes of FLServer. Every server should have it.");
	info->SetSettings<Config>();
	info->SetTimers(&timers);
	info->SetReturnCode(&returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__TractorObjects, &TractorObjects);
	info->AddHook(IServerImpl__JettisonCargo, &JettisonCargo);
}
