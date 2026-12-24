/**
 * @date Feb, 2010
 * @author Cannon (Ported by Raikkonen)
 * @defgroup IPBan IP Ban
 * @brief
 * This plugin is used to ban players based on their IP address.
 *
 * @paragraph cmds Player Commands
 * There are no player commands in this plugin.
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - authchar <charname> - Allow a character to connect even if they are in a restricted IP range.
 * - reloadbans - Reload the bans from file.
 *
 * @paragraph configuration Configuration
 * No configuration file is needed.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */
#include "IPBan.h"
#include <Wildcard.hpp>

namespace Plugins::IPBan
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup IPBan
	 * @brief Read a file with the last login of a player. It has one line with the time, the login ID, the IP and sometimes a second login ID.
	 */
	static std::optional<Login> ReadLogin(const std::filesystem::path& path)
	{
		std::ifstream file(path);
		std::string line;
		if (!std::getline(file, line))
			return std::nullopt;

		// The values look like "id=1234", "ip=10.0.0.1" and "id2=5678"
		const auto id = GetParam(line, '\t', 1);
		const auto ip = GetParam(line, '\t', 2);
		const auto secondId = GetParam(line, '\t', 3);
		if (id.length() < 3 || ip.length() < 3)
		{
			Console::ConErr(std::format("ERR Corrupt loginid file {}", path.string()));
			return std::nullopt;
		}
		return Login {Trim(ip.substr(3)), Trim(id.substr(3)), secondId.length() > 4 ? Trim(secondId.substr(4)) : ""};
	}

	/** @ingroup IPBan
	 * @brief Return true if the login ID of this client is banned. The game does not tell us the login ID, so we look for it in the files that DSAM writes
	 * into the folder of the account. The right one has the same IP as the client.
	 */
	static bool IsLoginIdBanned(ClientId client, const std::string& ip)
	{
		const CAccount* account = Players.FindAccountFromClientID(client);
		if (!account)
			return false;

		std::error_code error;
		for (const auto& file : std::filesystem::directory_iterator(Hk::Client::GetAccountFolder(account), error))
		{
			if (!Wildcard::Fit("login_*.ini", ToLower(file.path().filename().string()).c_str()))
				continue;

			const auto login = ReadLogin(file.path());
			if (!login)
				continue;

			if (FLHookConfig::i()->general.debugMode)
				Console::ConInfo(std::format("Checking for ban on IP {} Login Id1 {} Id2 {} Client {}", login->ip, login->id, login->secondId, client));

			const auto isThisLogin = [&login](const std::string& ban) {
				return ban == login->id || ban == login->secondId;
			};
			if (login->ip == ip && !login->id.empty() && std::ranges::any_of(global->loginIdBans.Bans, isThisLogin))
			{
				Console::ConWarn(std::format("* Kicking player on Id ban: ip={} id1={} id2={}", login->ip, login->id, login->secondId));
				return true;
			}
		}
		return false;
	}

	/** @ingroup IPBan
	 * @brief Return true if this client is on a banned IP range or has a banned login ID.
	 */
	static bool IsBanned(ClientId client)
	{
		const auto ip = wstos(Hk::Admin::GetPlayerIP(client));
		return std::ranges::any_of(global->ipBans.Bans, [&ip](const std::string& ban) { return Wildcard::Fit(ban.c_str(), ip.c_str()); }) ||
		    IsLoginIdBanned(client, ip);
	}

	/** @ingroup IPBan
	 * @brief Return true if this client is in in the AuthenticatedAccounts.json file indicating that the client can connect even if they are otherwise on a
	 * restricted IP range.
	 */
	static bool IsAuthenticated(ClientId client)
	{
		const CAccount* acc = Players.FindAccountFromClientID(client);

		if (!acc)
			return false;

		std::wstring directory = Hk::Client::GetAccountDirName(acc);

		return (std::ranges::find(global->authenticatedAccounts.Accounts, directory) != global->authenticatedAccounts.Accounts.end());
	}

	/** @ingroup IPBan
	 * @brief Reload IP Bans from file.
	 */
	static void ReloadIPBans()
	{
		global->ipBans = Serializer::JsonToObject<IPBans>();

		if (FLHookConfig::i()->general.debugMode)
			Console::ConInfo(std::format("Loading IP bans from {}", global->ipBans.File()));

		Console::ConInfo(std::format("IP Bans [{}]", global->ipBans.Bans.size()));
	}

	/** @ingroup IPBan
	 * @brief Reload Login Id bans from file.
	 */
	static void ReloadLoginIdBans()
	{
		global->loginIdBans = Serializer::JsonToObject<LoginIdBans>();

		if (FLHookConfig::i()->general.debugMode)
			Console::ConInfo(std::format("Loading Login Id bans from {}", global->loginIdBans.File()));

		Console::ConInfo(std::format("Login Id Bans [{}]", global->loginIdBans.Bans.size()));
	}

	/** @ingroup IPBan
	 * @brief Reload Authenticated Accounts from file.
	 */
	static void ReloadAuthenticatedAccounts()
	{
		global->authenticatedAccounts = Serializer::JsonToObject<AuthenticatedAccounts>();

		if (FLHookConfig::i()->general.debugMode)
			Console::ConInfo(std::format("Loading Authenticated Accounts from {}", global->authenticatedAccounts.File()));

		Console::ConInfo(std::format("Authenticated Accounts [{}]", global->authenticatedAccounts.Accounts.size()));
	}

	/// Reload the ipbans file.
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);

		ReloadIPBans();
		ReloadLoginIdBans();
		ReloadAuthenticatedAccounts();
	}

	/** @ingroup IPBan
	 * @brief Check once per connection if a player is banned, and kick them after a delay in milliseconds if so.
	 */
	static void KickIfBanned(ClientId client, uint delay)
	{
		if (global->IPChecked[client])
			return;

		global->IPChecked[client] = true;
		if (IsBanned(client) && !IsAuthenticated(client))
		{
			AddKickLog(client, "IP banned");
			Hk::Player::MsgAndKick(client, global->config->BanMessage, delay);
		}
	}

	/** @ingroup IPBan
	 * @brief Hook on PlayerLaunch. Checks if player is banned and kicks if so.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		KickIfBanned(client, 15000);
	}

	/** @ingroup IPBan
	 * @brief Hook on BaseEnter. Checks if player is banned and kicks if so.
	 */
	void BaseEnter([[maybe_unused]] const uint& baseId, ClientId& client)
	{
		KickIfBanned(client, 7000);
	}

	/** @ingroup IPBan
	 * @brief Hook on ClearClientInfo. Resets the checked variable for the client Id.
	 */
	void ClearClientInfo(ClientId client)
	{
		global->IPChecked[client] = false;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// ADMIN COMMANDS
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @ingroup IPBan
	 * @brief Is called when an admin types ".reloadbans".
	 */
	void AdminCmd_ReloadBans(CCmds* cmds)
	{
		ReloadLoginIdBans();
		ReloadIPBans();
		ReloadAuthenticatedAccounts();
		cmds->Print("OK");
	}

	/** @ingroup IPBan
	 * @brief Is called when an admin types ".authchar".
	 */
	void AdminCmd_AuthenticateChar(CCmds* cmds, const CharacterName& characterName)
	{
		const auto acc = Hk::Client::GetAccountByCharName(characterName);
		if (acc.has_error())
		{
			cmds->PrintError(acc.error());
			return;
		}

		const auto directory = Hk::Client::GetAccountDirName(acc.value());
		if (auto& accounts = global->authenticatedAccounts.Accounts; std::ranges::find(accounts, directory) == accounts.end())
		{
			accounts.push_back(directory);
			Serializer::SaveToJson(global->authenticatedAccounts);
		}
		cmds->Print("OK");
	}

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"authchar", L"<charname>", AdminCmd_AuthenticateChar,
	        L"Lets the account of a character join even if its IP address or login ID is banned."),
	    AdminCommand(RIGHT_SUPERADMIN, L"reloadbans", L"", AdminCmd_ReloadBans, L"Reads the lists of banned IP addresses and login IDs again."),
	};
} // namespace Plugins::IPBan

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::IPBan;
REFL_AUTO(type(IPBans), field(Bans))
REFL_AUTO(type(LoginIdBans), field(Bans))
REFL_AUTO(type(AuthenticatedAccounts), field(Accounts))
REFL_AUTO(type(Config), field(BanMessage, AttrHelp("What banned players see before they are kicked.")));

DefaultDllMainSettings(LoadSettings);

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("IP Ban");
	pi->shortName("ip_ban");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo);
}
