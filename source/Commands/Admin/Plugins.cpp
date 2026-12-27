#include "Commands/Commands.hpp"

/**
 * @brief The command listplugins: lists the plugins that are loaded.
 * @param admin Who has typed the command.
 */
static void ListPlugins(CCmds* admin)
{
	for (const auto& data : PluginManager::ir())
		admin->Print(std::format("{} ({}) - {}", data->name, data->shortName, !data->paused ? "running" : "paused"));

	admin->Ok();
}

/**
 * @brief The command loadplugins: loads all plugins in the folder that are not loaded yet.
 * @param admin Who has typed the command.
 */
static void LoadPlugins(CCmds* admin)
{
	PluginManager::i()->loadAll(false, admin);
	admin->Ok();
}

/**
 * @brief The command loadplugin: loads a plugin.
 * @param admin Who has typed the command.
 * @param fileName The name of the DLL.
 */
static void LoadPlugin(CCmds* admin, const Text& fileName)
{
	PluginManager::i()->load(fileName, admin, false);
	admin->Ok();
}

/**
 * @brief The command reloadplugin: lets a plugin read its settings again.
 * @param admin Who has typed the command.
 * @param shortName The short name of the plugin.
 */
static void ReloadPlugin(CCmds* admin, const Text& shortName)
{
	if (!admin->HasFailed(PluginManager::i()->reload(wstos(shortName), admin)))
		admin->Ok();
}

/**
 * @brief The command unloadplugin: unloads a plugin until the server starts again.
 * @param admin Who has typed the command.
 * @param shortName The short name of the plugin.
 */
static void UnloadPlugin(CCmds* admin, const Text& shortName)
{
	if (const auto file = PluginManager::i()->unload(wstos(shortName)); !admin->HasFailed(file))
		admin->Print("OK", std::format("Unloaded {} ({}) until the server starts again.", wstos(shortName), wstos(file.value())));
}

/**
 * @brief The command enableplugin: loads a plugin, now and each time the server starts.
 * @param admin Who has typed the command.
 * @param fileName The name of the DLL.
 */
static void EnablePlugin(CCmds* admin, const Text& fileName)
{
	PluginManager::setLoadedOnStart(fileName, true);
	if (!PluginManager::i()->find(fileName))
		PluginManager::i()->load(fileName, admin, false);
	if (const auto plugin = PluginManager::i()->find(fileName))
		admin->Print("OK", std::format("Switched on {}. It is also loaded each time the server starts.", plugin->name));
}

/**
 * @brief The command disableplugin: unloads a plugin, and no longer loads it when the server starts.
 * @param admin Who has typed the command.
 * @param fileName The name of the DLL.
 */
static void DisablePlugin(CCmds* admin, const Text& fileName)
{
	PluginManager::setLoadedOnStart(fileName, false);
	const auto plugin = PluginManager::i()->find(fileName);
	const auto name = plugin ? plugin->name : wstos(fileName);
	if (plugin && !plugin->mayUnload)
	{
		admin->Print("This plugin stays loaded until the server starts again.",
		    std::format("Switched off {}, but it stays loaded until the server starts again.", name));
		admin->Ok();
		return;
	}
	if (plugin && admin->HasFailed(PluginManager::i()->unload(plugin->shortName)))
		return;
	admin->Print("OK", std::format("Switched off {}. It is no longer loaded when the server starts.", name));
}

std::vector<Command> AdminCommands::Plugins()
{
	return {
	    AdminCommand(RIGHT_PLUGINS, L"listplugins", L"", ListPlugins, L"Lists the plugins that are loaded."),
	    AdminCommand(RIGHT_PLUGINS, L"loadplugins", L"", LoadPlugins, L"Loads all plugins in the folder that are not loaded yet."),
	    AdminCommand(RIGHT_PLUGINS, L"loadplugin", L"<plugin filename>", LoadPlugin, L"Loads a plugin."),
	    AdminCommand(RIGHT_PLUGINS, L"reloadplugin", L"<plugin shortname>", ReloadPlugin, L"Lets a plugin read its settings again."),
	    AdminCommand(RIGHT_PLUGINS, L"unloadplugin", L"<plugin shortname>", UnloadPlugin, L"Unloads a plugin until the server starts again."),
	    AdminCommand(RIGHT_PLUGINS, L"enableplugin", L"<plugin filename>", EnablePlugin, L"Loads a plugin, now and each time the server starts."),
	    AdminCommand(RIGHT_PLUGINS, L"disableplugin", L"<plugin filename>", DisablePlugin, L"Unloads a plugin, and no longer loads it when the server starts."),
	};
}
