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

	const std::wstring notDockedMessage = L"You have to be docked at a base.";
	const std::wstring commoditiesMessage = L"You can't take commodities with you. Sell them first.";

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/arena.json"; }

		std::string command = "arena";
		SETTING(command, "The command that brings players to the arena, without the slash.");

		std::string base = "li02_01_base";
		SETTING(base, "Where the command brings players to: a base in the system for the fights.", Pick(GameList::Bases));

		std::vector<std::string> blockedSystems = {"fp7_system"};
		SETTING(blockedSystems, "The command can't be used in these systems.", Pick(GameList::Systems));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		std::array<ClientState, MAX_CLIENT_ID + 1> transferFlags {};
		ReturnCode returnCode = ReturnCode::Default;
		Config config;
		uint base = 0;
		std::vector<uint> blockedSystems;
	};
} // namespace Plugins::Arena
