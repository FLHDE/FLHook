#include "LoginSound.hpp"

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
	 * @param loginInfo The account and the password of the player.
	 * @param client The player.
	 */
	void Login([[maybe_unused]] struct SLoginInfo const& loginInfo, ClientId& client)
	{
		if (const auto& sounds = global->sounds; !sounds.empty())
			Hk::Client::PlaySoundEffect(client, sounds[Hk::Math::RandomInt(0, sounds.size() - 1)]);
	}
} // namespace Plugins::LoginSound

using namespace Plugins::LoginSound;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Login Sound");
	info->SetShortName("login_sound");
	info->SetDescription("Plays a sound when a player logs in. It is a random one from your list.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::IServerImpl__Login, &Login, HookStep::After);
}
