/**
 * @date Feb, 2010
 * @author Cannon (Ported by Laz 2022)
 * @defgroup CrashCatcher Crash Catcher
 * @brief
 * This plugin is used to catch and handle known crashes in FLServer. They are in Patches.cpp.
 *
 * @paragraph cmds Player Commands
 * There are no player commands in this plugin.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */

#include "CrashCatcher.h"

namespace Plugins::CrashCatcher
{
	static ReturnCode returnCode = ReturnCode::Default;

	//! When the characters are saved who have moved cargo, so that nobody has it twice after a crash
	static std::map<uint, mstime> saveTimes;

	static void SaveSoon(ClientId client)
	{
		saveTimes.try_emplace(client, Hk::Time::GetUnixMiliseconds() + 60000);
	}

	void TractorObjects(ClientId& client, [[maybe_unused]] const XTractorObjects& objects)
	{
		SaveSoon(client);
	}

	void JettisonCargo(ClientId& client, [[maybe_unused]] const XJettisonCargo& cargo)
	{
		SaveSoon(client);
	}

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

	void LoadSettings()
	{
		InstallPatches(Serializer::JsonToObject<Config>());
	}
} // namespace Plugins::CrashCatcher

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::CrashCatcher;

REFL_AUTO(type(Config), field(npcVisibilityDistance, AttrHelp("From how far away NPCs can be seen, in metres. 0 leaves it as it is in the game.")),
    field(npcPersistDistance, AttrHelp("How far away NPCs disappear, in metres. 0 leaves it as it is in the game.")),
    field(npcSpawnDistance, AttrHelp("How far away NPCs appear, in metres. 0 leaves it as it is in the game.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Crash Catcher");
	pi->shortName("crash_catcher");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->timers(&timers);
	pi->returnCode(&returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__TractorObjects, &TractorObjects);
	pi->emplaceHook(HookedCall::IServerImpl__JettisonCargo, &JettisonCargo);
}
