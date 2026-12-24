// The least that a plugin needs. Copy this folder to start a new one.

#include "Main.hpp"

namespace Plugins::Template
{
	const auto global = std::make_unique<Global>();

	/** @brief Reads the settings. It is called again when an admin has changed them, while the plugin is running. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	/**
	 * @brief The command /template. FLHook reads the number, and tells the player if they type something else. See FLHook/Features/Commands.hpp for the types
	 * that an argument can have.
	 * @param client The player.
	 * @param number The number that the player has typed.
	 */
	void UserCmdTemplate(ClientId client, uint number)
	{
		if (global->config.overrideUserNumber)
		{
			PrintUserCmdText(client, std::format(L"The gods decided your number is actually: {}", Hk::Math::RandomInt(1, 6)));
			return;
		}

		if (number > 0)
		{
			PrintUserCmdText(client, L"You put in the following number: " + std::to_wstring(number));
		}
		else
		{
			PrintUserCmdText(client, L"The number has to be more than 0.");
		}
	}

	const std::vector commands = {
	    PlayerCommand(L"/template", L"<number>", UserCmdTemplate, L"Outputs a user provided non-zero number."),
	};

	/**
	 * @brief The admin command "template": shows the number again.
	 * @param cmds Who has typed the command.
	 * @param number The number that the admin has typed.
	 */
	void AdminCmdTemplate(CCmds* cmds, float number)
	{
		cmds->Print(std::format("Template is {}", number));
	}

	// Each command needs the right that an admin must have for it
	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"template", L"<number>", AdminCmdTemplate, L"An example of a command for admins."),
	};
} // namespace Plugins::Template

using namespace Plugins::Template;

REFL_AUTO(type(Config), field(overrideUserNumber, AttrHelp("Changes what the example command of the template shows.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	// The name that players and admins see
	pi->name("Template");
	// In lower case and without spaces, for example for the admin command unloadplugin
	pi->shortName("template");
	pi->description("What the plugin is for, in one or two sentences. The window shows this.");
	// Shows the settings in the window of the server
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
