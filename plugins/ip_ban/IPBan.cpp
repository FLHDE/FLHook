#include "IPBan.hpp"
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
	static bool IsLoginIdBanned(ClientId client, std::string_view ip)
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

			if (FLHookConfig::Get()->general.debugMode)
				Console::ConInfo(std::format("Checking for ban on IP {} Login Id1 {} Id2 {} Client {}", login->ip, login->id, login->secondId, client));

			const auto isThisLogin = [&login](std::string_view ban) {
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
		const auto ip = ToNarrow(Hk::Admin::GetPlayerIP(client));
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
		const CAccount* account = Players.FindAccountFromClientID(client);

		if (!account)
			return false;

		std::wstring directory = Hk::Client::GetAccountDirName(account);

		return std::ranges::find(global->config.allowedAccounts, directory) != global->config.allowedAccounts.end();
	}

	/**
	 * @brief Checks whether a player is a superadmin.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool IsSuperadmin(ClientId client)
	{
		const auto rights = Hk::Admin::GetAdmin(client);
		return rights.has_value() && ToLower(rights.value()).find(L"superadmin") != std::wstring::npos;
	}

	/**
	 * @brief Checks whether others from the IP address of a player are already online, and take all places that it has.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool HasTooManyConnections(ClientId client)
	{
		const uint limit = global->config.connectionsPerIp;
		if (limit == 0 || IsSuperadmin(client))
			return false;

		const auto ip = Hk::Admin::GetPlayerIP(client);
		const auto isOther = [client, &ip](const auto& checked) {
			const ClientId other = checked.first;
			return checked.second && other != client && Hk::Client::IsValidClientID(other) && Hk::Admin::GetPlayerIP(other) == ip;
		};
		return !ip.empty() && std::ranges::count_if(global->checkedClients, isOther) >= static_cast<int>(limit);
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		const auto& config = global->config;
		Console::ConInfo(std::format("{} IP addresses and {} login IDs are banned, {} accounts are always allowed",
		    config.bannedIps.size(),
		    config.bannedLoginIds.size(),
		    config.allowedAccounts.size()));
	}

	/**
	 * @brief Checks once per connection whether a player may be here, and kicks them if not.
	 * @param client The player.
	 * @param delay How long they can read the message, in milliseconds.
	 */
	static void CheckPlayer(ClientId client, uint delay)
	{
		if (global->checkedClients[client])
			return;

		global->checkedClients[client] = true;
		if (IsAuthenticated(client))
			return;

		if (IsBanned(client))
		{
			AddKickLog(client, "IP banned");
			Hk::Player::MsgAndKick(client, global->config.banMessage, delay);
		}
		else if (HasTooManyConnections(client))
		{
			AddKickLog(client, "Too many players from this IP address");
			Hk::Player::MsgAndKick(client,
			    std::format(L"Only {} player{} can be online from your IP address.",
			        global->config.connectionsPerIp,
			        global->config.connectionsPerIp == 1 ? L"" : L"s"),
			    delay);
		}
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		CheckPlayer(client, 15000);
	}

	/**
	 * @brief Called when a player has docked.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void BaseEnter([[maybe_unused]] const uint& baseId, ClientId& client)
	{
		CheckPlayer(client, 7000);
	}

	/**
	 * @brief Forgets that a player was checked.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->checkedClients[client] = false;
	}

	/**
	 * @brief The admin command "reloadbans": reads the lists of banned addresses and login IDs again.
	 * @param admin Who has typed the command.
	 */
	void AdminCmdReloadBans(CCmds* admin)
	{
		LoadSettings();
		admin->Print("OK",
		    std::format(
		        "Read the lists again: {} IP addresses and {} login IDs are banned.", global->config.bannedIps.size(), global->config.bannedLoginIds.size()));
	}

	/**
	 * @brief The admin command "authchar": always lets an account connect.
	 * @param admin Who has typed the command.
	 * @param characterName A character on the account.
	 */
	void AdminCmdAuthenticateChar(CCmds* admin, const CharacterName& characterName)
	{
		const auto account = Hk::Client::GetAccountByCharName(characterName);
		if (admin->HasFailed(account))
			return;

		const auto directory = Hk::Client::GetAccountDirName(account.value());
		if (auto& accounts = global->config.allowedAccounts; std::ranges::find(accounts, directory) == accounts.end())
		{
			accounts.push_back(directory);
			Serializer::SaveToJson(global->config);
		}
		admin->Print("OK", std::format("The account of {} can always connect now.", ToNarrow(characterName)));
	}

	const std::vector adminCommands = {
	    AdminCommand(RIGHT_SUPERADMIN, L"authchar", L"<player>", AdminCmdAuthenticateChar,
	        L"Lets the account of a character join even if its IP address or login ID is banned."),
	    AdminCommand(RIGHT_SUPERADMIN, L"reloadbans", L"", AdminCmdReloadBans, L"Reads the lists of banned IP addresses and login IDs again."),
	};
} // namespace Plugins::IPBan

using namespace Plugins::IPBan;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("IP Ban");
	info->SetShortName("ip_ban");
	info->SetDescription("Bans players by their IP address, or by the login ID that Freelancer keeps in the registry of their computer. Can also limit "
	                     "how many can join from the same address.");
	info->SetSettings<Config>();
	info->SetAdminCommands(&adminCommands);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__BaseEnter, &BaseEnter);
	info->AddHook(IServerImpl__PlayerLaunch, &PlayerLaunch);
	info->AddHook(FLHook__ClearClientInfo, &ClearClientInfo, After);
}
