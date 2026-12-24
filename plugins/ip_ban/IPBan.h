#pragma once

#include <FLHook.hpp>

struct Config final : Reflectable
{
	std::string File() override { return "config/ip_ban.json"; }
	std::wstring banMessage = L"You are banned, please contact an administrator";
	std::vector<std::string> bannedIps = {"192.0.2.*"};
	std::vector<std::string> bannedLoginIds = {"example"};
	std::vector<std::wstring> allowedAccounts;
};

//! The last login of a player from one of their IPs
struct Login
{
	std::string ip;
	std::string id;
	std::string secondId;
};

struct Global final
{
	ReturnCode returncode = ReturnCode::Default;
	std::unique_ptr<Config> config = nullptr;

	std::map<uint, bool> IPChecked;
};
