#include "ServerStatus.hpp"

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
		global->discordMessage = Serializer::JsonToObject<DiscordMessage>();
		global->hasDiscordProblem = false;
		global->isDiscordOff = false;
		const auto folder = GetFile().parent_path();
		if (!folder.empty() && !std::filesystem::exists(folder))
		{
			std::error_code error;
			std::filesystem::create_directories(folder, error);
			if (error)
			{
				Console::ConWarn(std::format(
				    "Server Status: unable to create the directory {} ({}). Stats will not be exported.", ToNarrow(folder.wstring()), error.message()));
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
			const auto* system = Universe::get_system(player.systemId);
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
				Console::ConWarn(std::format("Server Status: unable to open {} for writing. Stats will not be exported.", ToNarrow(GetFile().wstring())));
			}
			return;
		}
		file << nlohmann::json {{"serverload", CoreGlobals::GetConst()->serverLoadInMs}, {"players", players}};
	}

	/**
	 * @brief Called when a player has left the server.
	 * @param client The player.
	 * @param state How the connection has ended.
	 */
	void AfterDisConnect([[maybe_unused]] ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		ExportJSON();
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void AfterPlayerLaunch([[maybe_unused]] const uint& ship, [[maybe_unused]] ClientId& client)
	{
		ExportJSON();
	}

	/**
	 * @brief Called when a player has selected a character.
	 * @param characterFileName The character file.
	 * @param client The player.
	 */
	void AfterCharacterSelect([[maybe_unused]] const std::string& characterFileName, [[maybe_unused]] ClientId& client)
	{
		ExportJSON();
	}

	const std::vector<Timer> timers = {{UpdateDiscord, 60}};
} // namespace Plugins::ServerStatus

using namespace Plugins::ServerStatus;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Server Status");
	info->SetShortName("server_status");
	info->SetDescription("Writes who is online and how the server is doing into a JSON file, for example for a website. Can also show it in Discord.");
	info->SetSettings<Config>();
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__PlayerLaunch, &AfterPlayerLaunch, After);
	info->AddHook(IServerImpl__DisConnect, &AfterDisConnect, After);
	info->AddHook(IServerImpl__CharacterSelect, &AfterCharacterSelect, After);
	info->AddHook(IServerImpl__Shutdown, &SayGoodbyeToDiscord);
}
