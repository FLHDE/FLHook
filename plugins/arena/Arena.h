#pragma once

#include <FLHook.hpp>

namespace Plugins::Arena
{
	/** @brief Where a player goes when they undock. */
	enum class ClientState
	{
		None,
		Transfer,
		Return
	};

	const std::wstring StrInfo1 = L"You have to be docked at a base.";
	const std::wstring StrInfo2 = L"You can't take commodities with you. Sell them first.";

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/arena.json"; }
		std::string command = "arena";
		std::string base = "li02_01_base";
		std::vector<std::string> blockedSystems = {"fp7_system"};
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		std::array<ClientState, MaxClientId + 1> transferFlags {};
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		uint base = 0;
		std::vector<uint> blockedSystems;
	};
} // namespace Plugins::Arena
