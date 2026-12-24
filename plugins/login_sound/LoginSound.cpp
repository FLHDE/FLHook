#include "LoginSound.h"

namespace Plugins::LoginSound
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->sounds = CreateIDs(global->config.sounds);
	}

	/**
	 * @brief Plays one of the sounds when a player logs in.
	 * @param li The account and the password of the player.
	 * @param client The player.
	 */
	void Login([[maybe_unused]] struct SLoginInfo const& li, ClientId& client)
	{
		if (const auto& sounds = global->sounds; !sounds.empty())
			Hk::Client::PlaySoundEffect(client, sounds[Hk::Math::RandomInt(0, sounds.size() - 1)]);
	}
} // namespace Plugins::LoginSound

using namespace Plugins::LoginSound;
REFL_AUTO(type(Config), field(sounds, AttrPick(GameList::Sounds), AttrHelp("One of these is played when a player logs in.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Login Sound");
	pi->shortName("login_sound");
	pi->description("Plays a sound when a player logs in. It is a random one from your list.");
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Login, &Login, HookStep::After);
}
