/**
 * @date 2022
 * @author Raikkonen
 * @defgroup LoginSound Login Sound
 * @brief
 * The plugin plays a random sound upon player login. To be expanded upon.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *	"sounds": ["dock_not_allowed", "dock_granted"]
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

// Includes
#include "LoginSound.h"

namespace Plugins::LoginSound
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		Config conf = Serializer::JsonToObject<Config>();

		for (const auto& sound : conf.sounds)
			conf.sound_ids.push_back(CreateID(sound.c_str()));

		global->config = std::make_unique<Config>(std::move(conf));
	}

	void Login([[maybe_unused]] struct SLoginInfo const& li, ClientId& client)
	{
		// Player sound when player logs in

		if (const auto& sounds = global->config->sound_ids; !sounds.empty())
			Hk::Client::PlaySoundEffect(client, sounds[Hk::Math::RandomInt(0, sounds.size() - 1)]);
	}
} // namespace Plugins::LoginSound

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::LoginSound;
// REFL_AUTO must be global namespace
REFL_AUTO(type(Config), field(sounds, AttrPick(GameList::Sounds), AttrHelp("One of these is played when a player logs in.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Login Sound");
	pi->shortName("login_sound");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Login, &Login, HookStep::After);
}
