#pragma once

#include <FLHook.hpp>

/** @brief The settings of the plugin. */
struct Config final : Reflectable
{
	std::string File() override { return "config/ip_ban.json"; }

	std::wstring banMessage = L"You are banned, please contact an administrator";
	SETTING(banMessage, "What banned players see before they are kicked.");

	std::vector<std::string> bannedIps = {"192.0.2.*"};
	SETTING(bannedIps, "Players with one of these IP addresses are kicked. * stands for anything, for example 10.0.*, and ? for one character.");

	std::vector<std::string> bannedLoginIds = {"example"};
	SETTING(bannedLoginIds, "Players with one of these login IDs are kicked. The login IDs are in the login_ files in the folders of the accounts.");

	uint connectionsPerIp = 0;
	SETTING(connectionsPerIp,
	    "How many players can be online from the same IP address. Whoever joins after that is kicked, except for superadmins. 0 allows any number.",
	    Title("Connections per IP"));

	std::vector<std::wstring> allowedAccounts;
	SETTING(allowedAccounts,
	    "These accounts can join in any case. This is the name of the folder of the account, for example 12-3456abcd. The command .authchar adds the account "
	    "of a character.");
};

/** @brief The last login of a player from one of their IPs. */
struct Login
{
	std::string ip;
	std::string id;
	std::string secondId;
};

/** @brief What the plugin keeps while it runs. */
struct Global final
{
	ReturnCode returnCode = ReturnCode::Default;
	Config config;

	std::map<uint, bool> checkedClients;
};
