/**
 * @date Jan 2023
 * @author Raikkonen
 * @defgroup ServerStatus Server Status
 * @brief
 * The plugin collects various statistics and exports them into a JSON for later view.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

// Includes
#include "ServerStatus.h"

namespace Plugins::ServerStatus
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup ServerStatus
	 * @brief Load configuration file
	 */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		const auto folder = std::filesystem::path(global->config.file).parent_path();
		if (!folder.empty() && !std::filesystem::exists(folder))
		{
			std::error_code ec;
			std::filesystem::create_directories(folder, ec);
			if (ec)
			{
				Console::ConWarn(
				    std::format("Server Status: unable to create the directory {} ({}). Stats will not be exported.", folder.string(), ec.message()));
			}
		}
	}

	/** @ingroup ServerStatus
	 * @brief Function to export load and player data to a json file
	 */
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

		std::ofstream file(global->config.file);
		if (!file.is_open())
		{
			// This runs on every launch and disconnect, so only complain about an unwritable path once.
			static bool warned = false;
			if (!warned)
			{
				warned = true;
				Console::ConWarn(std::format("Server Status: unable to open {} for writing. Stats will not be exported.", global->config.file));
			}
			return;
		}
		file << nlohmann::json {{"serverload", CoreGlobals::c()->serverLoadInMs}, {"players", players}};
	}

	/** @ingroup ServerStatus
	 * @brief Hook for updating stats
	 */
	void DisConnect_AFTER([[maybe_unused]] uint client, [[maybe_unused]] enum EFLConnection state)
	{
		ExportJSON();
	}

	/** @ingroup ServerStatus
	 * @brief Hook for updating stats
	 */
	void PlayerLaunch_AFTER([[maybe_unused]] const uint& ship, [[maybe_unused]] ClientId& client)
	{
		ExportJSON();
	}

	/** @ingroup ServerStatus
	 * @brief Hook for updating stats
	 */
	void CharacterSelect_AFTER([[maybe_unused]] const std::string& charFilename, [[maybe_unused]] ClientId& client)
	{
		ExportJSON();
	}
} // namespace Plugins::ServerStatus

using namespace Plugins::ServerStatus;
REFL_AUTO(type(Config),
    field(file, AttrNotEmptyNotWhiteSpace<std::string> {},
        AttrHelp("Where the list of players who are online is saved, for example for a website. The folder is created if needed.")));

DefaultDllMainSettings(LoadSettings);

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Server Status");
	pi->shortName("server_status");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect_AFTER, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect_AFTER, HookStep::After);
}
