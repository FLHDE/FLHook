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
 * @brief The command reloadplugin: unloads a plugin and loads it again.
 * @param admin Who has typed the command.
 * @param shortName The short name of the plugin.
 */
static void ReloadPlugin(CCmds* admin, const Text& shortName)
{
	const auto unloadedPlugin = PluginManager::i()->unload(wstos(shortName));
	if (admin->HasFailed(unloadedPlugin))
		return;

	PluginManager::i()->load(unloadedPlugin.value(), admin, false);
	admin->Ok();
}

/**
 * @brief The command unloadplugin: unloads a plugin until the server starts again.
 * @param admin Who has typed the command.
 * @param shortName The short name of the plugin.
 */
static void UnloadPlugin(CCmds* admin, const Text& shortName)
{
	if (!admin->HasFailed(PluginManager::i()->unload(wstos(shortName))))
		admin->Ok();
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
	admin->Ok();
}

/**
 * @brief The command disableplugin: unloads a plugin, and no longer loads it when the server starts.
 * @param admin Who has typed the command.
 * @param fileName The name of the DLL.
 */
static void DisablePlugin(CCmds* admin, const Text& fileName)
{
	PluginManager::setLoadedOnStart(fileName, false);
	if (const auto plugin = PluginManager::i()->find(fileName); plugin && !plugin->mayUnload)
		admin->Print("This plugin stays loaded until the server starts again.");
	else if (plugin && admin->HasFailed(PluginManager::i()->unload(plugin->shortName)))
		return;
	admin->Ok();
}

std::vector<Command> AdminCommands::Plugins()
{
	return {
	    AdminCommand(RIGHT_PLUGINS, L"listplugins", L"", ListPlugins, L"Lists the plugins that are loaded."),
	    AdminCommand(RIGHT_PLUGINS, L"loadplugins", L"", LoadPlugins, L"Loads all plugins in the folder that are not loaded yet."),
	    AdminCommand(RIGHT_PLUGINS, L"loadplugin", L"<plugin filename>", LoadPlugin, L"Loads a plugin."),
	    AdminCommand(
	        RIGHT_PLUGINS, L"reloadplugin", L"<plugin shortname>", ReloadPlugin, L"Unloads a plugin and loads it again, for example to use new settings."),
	    AdminCommand(RIGHT_PLUGINS, L"unloadplugin", L"<plugin shortname>", UnloadPlugin, L"Unloads a plugin until the server starts again."),
	    AdminCommand(RIGHT_PLUGINS, L"enableplugin", L"<plugin filename>", EnablePlugin, L"Loads a plugin, now and each time the server starts."),
	    AdminCommand(RIGHT_PLUGINS, L"disableplugin", L"<plugin filename>", DisablePlugin, L"Unloads a plugin, and no longer loads it when the server starts."),
	};
}
