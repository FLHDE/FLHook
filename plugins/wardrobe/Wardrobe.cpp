/**
 * @date Jan, 2023
 * @author Raikkonen, ported by Nen
 * @defgroup Wardrobe Wardrobe
 * @brief
 * The Wardrobe plugin allows players to change their body and head models from a defined list of allowed models.
 *
 * @paragraph cmds Player Commands
 * -wardrobe list <head/body> - lists available heads or bodies
 * -wardrobe change <head/body> <name> - changes your character model to selected head or body
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "bodies": {
 *         "ExampleBody": "ku_edo_body"
 *     },
 *     "heads": {
 *         "ExampleHead": "ku_edo_head"
 *     }
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "Wardrobe.h"

namespace Plugins::Wardrobe
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	enum class Part
	{
		Head,
		Body,
	};

	//! Tells the player if they are not in a base.
	bool IsInBase(ClientId client)
	{
		if (Hk::Player::GetCurrentBase(client).has_value())
			return true;

		PrintUserCmdText(client, L"ERR Not in base");
		return false;
	}

	void UserCmdShowWardrobe(ClientId client, Part part)
	{
		if (!IsInBase(client))
			return;

		std::wstring names;
		for (const auto& name : (part == Part::Head ? global->config->heads : global->config->bodies) | std::views::keys)
			names += stows(name) + L" | ";

		PrintUserCmdText(client, part == Part::Head ? L"Heads:" : L"Bodies:");
		PrintUserCmdText(client, names);
	}

	void UserCmdChangeCostume(ClientId client, Part part, const std::wstring& name)
	{
		if (!IsInBase(client))
			return;

		const auto& costumes = part == Part::Head ? global->config->heads : global->config->bodies;
		const auto costume = costumes.find(wstos(name));
		if (costume == costumes.end())
		{
			PrintUserCmdText(client,
			    part == Part::Head ? L"ERR Head not found. Use \"/wardrobe list head\" to get available heads."
			                       : L"ERR Body not found. Use \"/wardrobe list body\" to get available bodies.");
			return;
		}

		// Saving the characters forces an anti-cheat checks and fixes
		// up a multitude of other problems.
		Hk::Player::SaveChar(client);
		if (!Hk::Client::IsValidClientID(client))
			return;

		const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
		const std::string file = Hk::Client::GetCharFilePath(Players.FindAccountFromClientID(client), characterName);
		const std::string key = part == Part::Head ? "head" : "body";
		const std::string value = " " + costume->second;

		global->offlineChanges.Add(std::format("User {} costume change to {}", wstos(characterName), costume->second),
		    {characterName},
		    L"Updating character, please wait 10 seconds before reconnecting",
		    [file, key, value] { OfflineChanges::EditCharFile(file, [&] { IniWrite(file, "Player", key, value); }); });
	}

	const std::vector<Timer> timers = {{[] { global->offlineChanges.Process(); }, 1}};

	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// USER COMMAND PROCESSING
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	// Define usable chat commands here
	const std::vector commands = {
	    PlayerCommand(L"/wardrobe list", L"<head/body>", UserCmdShowWardrobe, L"Lists the available heads or bodies."),
	    PlayerCommand(L"/wardrobe change", L"<head/body> <name>", UserCmdChangeCostume, L"Changes your head or body to the chosen model."),
	};

} // namespace Plugins::Wardrobe

using namespace Plugins::Wardrobe;

REFL_AUTO(type(Config),
    field(heads, AttrPick(GameList::None, GameList::BodyParts), AttrHelp("The heads that players can choose, each with a name for the players.")),
    field(bodies, AttrPick(GameList::None, GameList::BodyParts), AttrHelp("The bodies that players can choose, each with a name for the players.")));

DefaultDllMainSettings(LoadSettings);

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Wardrobe");
	pi->shortName("wardrobe");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
