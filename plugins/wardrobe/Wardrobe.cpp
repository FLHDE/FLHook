#include "Wardrobe.h"

namespace Plugins::Wardrobe
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief What can be changed. */
	enum class Part
	{
		Head,
		Body,
	};

	/**
	 * @brief Checks whether a player is docked at a base, and tells them if not.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	bool IsInBase(ClientId client)
	{
		if (Hk::Player::GetCurrentBase(client).has_value())
			return true;

		PrintUserCmdText(client, L"You have to be docked at a base.");
		return false;
	}

	/**
	 * @brief The command /wardrobe: without a name it lists what players can choose.
	 * @param client The player.
	 * @param part Whether it is about the head or the body.
	 * @param name The name of the costume in the settings.
	 */
	void UserCmdWardrobe(ClientId client, Part part, const std::optional<std::wstring>& name)
	{
		if (!IsInBase(client))
			return;

		const auto& costumes = part == Part::Head ? global->config.heads : global->config.bodies;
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

		const auto costume = std::ranges::find_if(costumes, [&](const auto& item) { return ToLower(stows(item.first)) == ToLower(*name); });
		if (costume == costumes.end())
		{
			PrintUserCmdText(client, std::format(L"There is no {0} {1}. Type /wardrobe {0} to see what you can choose.", kind, *name));
			return;
		}

		// If the server finds something wrong with a player when it saves the character, it kicks them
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

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// USER COMMAND PROCESSING
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Wardrobe");
	pi->shortName("wardrobe");
	pi->description("Players can change the head and the body of their character. You choose which ones there are.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
