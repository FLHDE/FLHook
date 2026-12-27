#include "ServerStatus.h"

namespace Plugins::ServerStatus
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Finds the file from the settings.
	 * @return Its path. The folders in it can have any letters.
	 */
	static std::filesystem::path GetFile()
	{
		return Utf8ToWString(global->config.file);
	}

	/** @brief Reads the settings, and creates the folder for the file. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		const auto folder = GetFile().parent_path();
		if (!folder.empty() && !std::filesystem::exists(folder))
		{
			std::error_code ec;
			std::filesystem::create_directories(folder, ec);
			if (ec)
			{
				Console::ConWarn(
				    std::format("Server Status: unable to create the directory {} ({}). Stats will not be exported.", wstos(folder.wstring()), ec.message()));
			}
		}
	}

	/** @brief Writes the load of the server and the players to the file. */
	void ExportJSON()
	{
		nlohmann::json players = nlohmann::json::array();
		for (const auto& player : Hk::Admin::GetPlayers())
		{
			const int group = Players.GetGroupID(player.client);
			const auto* ship = Archetype::GetShip(Players[player.client].shipArchetype);
			const auto* system = Universe::get_system(player.iSystem);
			players.push_back({
			    {"name", WStringToUtf8(player.character)},
			    {"rank", std::to_string(Hk::Player::GetRank(player.client).value_or(0))},
			    {"group", group ? std::to_string(group) : "None"},
			    {"ship", ship ? WStringToUtf8(Hk::Message::GetWStringFromIdS(ship->iIdsName)) : "Unknown"},
			    {"system", system ? WStringToUtf8(Hk::Message::GetWStringFromIdS(system->strid_name)) : "Unknown"},
			});
		}

		std::ofstream file(GetFile());
		if (!file.is_open())
		{
			// This runs on every launch and disconnect, so only complain about an unwritable path once.
			static bool warned = false;
			if (!warned)
			{
				warned = true;
				Console::ConWarn(std::format("Server Status: unable to open {} for writing. Stats will not be exported.", wstos(GetFile().wstring())));
			}
			return;
		}
		file << nlohmann::json {{"serverload", CoreGlobals::c()->serverLoadInMs}, {"players", players}};
	}

	/**
	 * @brief Called when a player has left the server.
	 * @param client The player.
	 * @param state How the connection has ended.
	 */
	void DisConnect_AFTER([[maybe_unused]] ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		ExportJSON();
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch_AFTER([[maybe_unused]] const uint& ship, [[maybe_unused]] ClientId& client)
	{
		ExportJSON();
	}

	/**
	 * @brief Called when a player has selected a character.
	 * @param charFilename The character file.
	 * @param client The player.
	 */
	void CharacterSelect_AFTER([[maybe_unused]] const std::string& charFilename, [[maybe_unused]] ClientId& client)
	{
		ExportJSON();
	}
} // namespace Plugins::ServerStatus

using namespace Plugins::ServerStatus;
REFL_AUTO(type(Config),
    field(file, AttrFile {}, AttrNotEmptyNotWhiteSpace<std::string> {},
        AttrHelp("Where the list of players who are online is saved, for example for a website. The folder is created if needed.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Server Status");
	pi->shortName("server_status");
	pi->description("Writes who is online and how the server is doing into a JSON file, for example for a website.");
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect_AFTER, HookStep::After);
}
