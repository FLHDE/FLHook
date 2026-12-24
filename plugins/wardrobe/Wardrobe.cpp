/**
 * @date Jan, 2023
 * @author Raikkonen, ported by Nen
 * @defgroup Wardrobe Wardrobe
 * @brief
 * The Wardrobe plugin allows players to change their body and head models from a defined list of allowed models.
 *
 * @paragraph cmds Player Commands
 * -wardrobe <head/body> [name] - changes your character model to selected head or body, or lists the available ones
 *
 * @paragraph adminCmds Admin Commands
 * None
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

		PrintUserCmdText(client, L"You have to be docked at a base.");
		return false;
	}

	void UserCmdWardrobe(ClientId client, Part part, const std::optional<std::wstring>& name)
	{
		if (!IsInBase(client))
			return;

		const auto& costumes = part == Part::Head ? global->config->heads : global->config->bodies;
		const auto* kind = part == Part::Head ? L"head" : L"body";
		if (!name)
		{
			std::wstring names;
			for (const auto& costume : costumes | std::views::keys)
				names += (names.empty() ? L"" : L", ") + stows(costume);

			PrintUserCmdText(client, names.empty() ? L"There is nothing that you could choose." : names);
			if (!names.empty())
				PrintUserCmdText(client, std::format(L"Type /wardrobe {} and a name to change it.", kind));
			return;
		}

		const auto costume = costumes.find(wstos(*name));
		if (costume == costumes.end())
		{
			PrintUserCmdText(client, std::format(L"There is no {0} {1}. Type /wardrobe {0} to see what you can choose.", kind, *name));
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
	    PlayerCommand(L"/wardrobe", L"<head/body> [name]", UserCmdWardrobe, L"Changes your head or body. Without a name, it lists what you can choose."),
	};

} // namespace Plugins::Wardrobe

using namespace Plugins::Wardrobe;

REFL_AUTO(type(Config),
    field(heads, AttrPick(GameList::None, GameList::BodyParts), AttrColumns("Name", "Head"),
        AttrHelp("The heads that players can choose. They type the name in the chat, so it can't have spaces.")),
    field(
        bodies, AttrPick(GameList::None, GameList::BodyParts), AttrColumns("Name", "Body"), AttrHelp("The bodies that players can choose, in the same way.")));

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
