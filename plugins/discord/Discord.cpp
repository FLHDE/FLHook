/**
 * @brief A bot on Discord shows how many players are online, and lists them with the command /online. It can also connect the chat of the game to a channel.
 * Other plugins can write to Discord with it.
 *
 * @defgroup Discord Discord
 *
 * @par Settings
 * This plugin has settings. It creates the file with its default settings if there is none.
 */

#include "Discord.hpp"

namespace Plugins::Discord
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Loads the settings from the file, and connects again. */
	static void LoadSettings()
	{
		Disconnect();
		global->config = Serializer::JsonToObject<Config>();
		if (global->config.address.ends_with('/'))
			global->config.address.pop_back();
		if (!global->config.chatChannel.empty() && !IsChannelId(global->config.chatChannel))
		{
			Console::ConErr("Discord: the setting chatChannel has to be the ID of the channel, which is a long number.");
			global->config.chatChannel.clear();
		}
		if (global->config.token.empty())
			Console::ConWarn("Discord: there is no bot yet, because the setting token is empty.");
	}

	/** @brief Takes the bot offline, and waits for it, so that nothing is left of the plugin. */
	static void BeforeUnload()
	{
		constexpr std::chrono::seconds PATIENCE(3);
		Disconnect();
		WaitForThreads(PATIENCE);
	}

	/** @brief Does what there is to do. Nothing of it waits for Discord. */
	static void Update()
	{
		UpdateGateway();
		UpdateMessages();
	}

	const std::vector<Timer> timers = {{Update, 1}};

	/** @brief Lets other plugins use the functions of this one. */
	DiscordCommunicator::DiscordCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->Write = WriteToChannel;
		this->Escape = Discord::Escape;
	}
} // namespace Plugins::Discord

using namespace Plugins::Discord;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName(DiscordCommunicator::pluginName);
	info->SetShortName("discord");
	info->SetDescription("A bot on Discord shows how many players are online, and who. It can also connect the chat of the game to a channel.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->SetTimers(&timers);
	info->SetBeforeUnload(BeforeUnload);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__SubmitChat, &AfterSubmitChat, After);

	global->communicator = std::make_unique<DiscordCommunicator>(DiscordCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator.get());
}
