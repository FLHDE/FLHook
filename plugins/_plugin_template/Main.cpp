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
	 * @param admin Who has typed the command.
	 * @param number The number that the admin has typed.
	 */
	void AdminCmdTemplate(CCmds* admin, float number)
	{
		admin->Print(std::format("Template is {}", number));
	}

	// Each command needs the right that an admin must have for it
	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"template", L"<number>", AdminCmdTemplate, L"An example of a command for admins."),
	};
} // namespace Plugins::Template

using namespace Plugins::Template;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	// The name that players and admins see
	info->SetName("Template");
	// In lower case and without spaces, for example for the admin command unloadplugin
	info->SetShortName("template");
	info->SetDescription("What the plugin is for, in one or two sentences. The window shows this.");
	// Shows the settings in the window of the server
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetAdminCommands(&adminCommands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
