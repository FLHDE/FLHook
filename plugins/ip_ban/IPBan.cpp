#include "IPBan.h"
#include <Wildcard.hpp>

namespace Plugins::IPBan
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Reads a file with the last login of a player. It has one line with the time, the login ID, the IP and sometimes a second login ID.
	 * @param path The path of the file.
	 * @return The login, or nothing if the file has none.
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

	/**
	 * @brief Checks whether the login ID of a player is banned. The game does not tell us the login ID, so we look for it in the files of the account.
	 * @param client The player.
	 * @param ip The IP address of the player.
	 * @return True if that is the case.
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
			if (login->ip == ip && !login->id.empty() && std::ranges::any_of(global->config.bannedLoginIds, isThisLogin))
			{
				Console::ConWarn(std::format("* Kicking player on Id ban: ip={} id1={} id2={}", login->ip, login->id, login->secondId));
				return true;
			}
		}
		return false;
	}

	/**
	 * @brief Checks whether a player has a banned IP address or a banned login ID.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool IsBanned(ClientId client)
	{
		const auto ip = wstos(Hk::Admin::GetPlayerIP(client));
		return std::ranges::any_of(global->config.bannedIps, [&ip](const std::string& ban) { return Wildcard::Fit(ban.c_str(), ip.c_str()); }) ||
		    IsLoginIdBanned(client, ip);
	}

	/**
	 * @brief Checks whether the account of a player can always connect, even with a banned address.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool IsAuthenticated(ClientId client)
	{
		const CAccount* acc = Players.FindAccountFromClientID(client);

		if (!acc)
			return false;

		std::wstring directory = Hk::Client::GetAccountDirName(acc);

		return std::ranges::find(global->config.allowedAccounts, directory) != global->config.allowedAccounts.end();
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		auto& config = global->config;
		Console::ConInfo(std::format("{} IP addresses and {} login IDs are banned, {} accounts are always allowed",
		    config.bannedIps.size(),
		    config.bannedLoginIds.size(),
		    config.allowedAccounts.size()));
	}

	/**
	 * @brief Checks once per connection whether a player is banned, and kicks them if so.
	 * @param client The player.
	 * @param delay How long they can read the message, in milliseconds.
	 */
	static void KickIfBanned(ClientId client, uint delay)
	{
		if (global->IPChecked[client])
			return;

		global->IPChecked[client] = true;
		if (IsBanned(client) && !IsAuthenticated(client))
		{
			AddKickLog(client, "IP banned");
			Hk::Player::MsgAndKick(client, global->config.banMessage, delay);
		}
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		KickIfBanned(client, 15000);
	}

	/**
	 * @brief Called when a player has docked.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void BaseEnter([[maybe_unused]] const uint& baseId, ClientId& client)
	{
		KickIfBanned(client, 7000);
	}

	/**
	 * @brief Forgets that a player was checked.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->IPChecked[client] = false;
	}

	/**
	 * @brief The admin command "reloadbans": reads the lists of banned addresses and login IDs again.
	 * @param cmds Who has typed the command.
	 */
	void AdminCmd_ReloadBans(CCmds* cmds)
	{
		LoadSettings();
		cmds->Print("OK",
		    std::format(
		        "Read the lists again: {} IP addresses and {} login IDs are banned.", global->config.bannedIps.size(), global->config.bannedLoginIds.size()));
	}

	/**
	 * @brief The admin command "authchar": always lets an account connect.
	 * @param cmds Who has typed the command.
	 * @param characterName A character on the account.
	 */
	void AdminCmd_AuthenticateChar(CCmds* cmds, const CharacterName& characterName)
	{
		const auto acc = Hk::Client::GetAccountByCharName(characterName);
		if (cmds->HasFailed(acc))
			return;

		const auto directory = Hk::Client::GetAccountDirName(acc.value());
		if (auto& accounts = global->config.allowedAccounts; std::ranges::find(accounts, directory) == accounts.end())
		{
			accounts.push_back(directory);
			Serializer::SaveToJson(global->config);
		}
		cmds->Print("OK", std::format("The account of {} can always connect now.", wstos(characterName)));
	}

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"authchar", L"<player>", AdminCmd_AuthenticateChar,
	        L"Lets the account of a character join even if its IP address or login ID is banned."),
	    AdminCommand(RIGHT_SUPERADMIN, L"reloadbans", L"", AdminCmd_ReloadBans, L"Reads the lists of banned IP addresses and login IDs again."),
	};
} // namespace Plugins::IPBan

using namespace Plugins::IPBan;
REFL_AUTO(type(Config), field(banMessage, AttrHelp("What banned players see before they are kicked.")),
    field(bannedIps, AttrHelp("Players with one of these IP addresses are kicked. * stands for anything, for example 10.0.*, and ? for one character.")),
    field(bannedLoginIds, AttrHelp("Players with one of these login IDs are kicked. The login IDs are in the login_ files in the folders of the accounts.")),
    field(allowedAccounts,
        AttrHelp("These accounts can join in any case. This is the name of the folder of the account, for example 12-3456abcd. The command .authchar adds the "
                 "account of a character.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("IP Ban");
	pi->shortName("ip_ban");
	pi->description("Bans players by their IP address, or by the login ID that Freelancer keeps in the registry of their computer.");
	pi->settings<Config>();
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
}
