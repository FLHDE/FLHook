// This is a template with the bare minimum to have a functional plugin.
//
// This is free software; you can redistribute it and/or modify it as
// you wish without restriction. If you do then I would appreciate
// being notified and/or mentioned somewhere.

// Includes
#include "Main.hpp"

namespace Plugins::Template
{
	const auto global = std::make_unique<Global>();

	// Put things that are performed on plugin load here!
	void LoadSettings()
	{
		// Load JSON config
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(std::move(config));
	}

	// Demo command. FLHook reads the number, and tells the player if they type something else. See FLHook/Features/Commands.hpp for the types that an argument
	// can have
	void UserCmdTemplate(ClientId client, uint number)
	{
		// Access our config value
		if (global->config->overrideUserNumber)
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
			PrintUserCmdText(client, L"ERR: You must provide a valid positive non-zero number.");
		}
	}

	// Define usable chat commands here
	const std::vector commands = {
	    PlayerCommand(L"/template", L"<number>", UserCmdTemplate, L"Outputs a user provided non-zero number."),
	};

	// Demo admin command
	void AdminCmdTemplate(CCmds* cmds, float number)
	{
		cmds->Print(std::format("Template is {}", number));
	}

	// Define usable admin commands here, with the right that an admin needs for each
	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"template", L"<number>", AdminCmdTemplate, L"An example of a command for admins."),
	};
} // namespace Plugins::Template

using namespace Plugins::Template;

REFL_AUTO(type(Config), field(overrideUserNumber, AttrHelp("Changes what the example command of the template shows.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	// Full name of your plugin
	pi->name("Template");
	// Shortened name, all lower case, no spaces. Abbreviation when possible.
	pi->shortName("template");
	pi->mayUnload(true);
	// Shows the settings in the window of the server
	pi->settings<Config>();
	pi->commands(&commands);
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
