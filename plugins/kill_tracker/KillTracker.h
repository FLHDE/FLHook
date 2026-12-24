#pragma once

#include <FLHook.hpp>

namespace Plugins::KillTracker
{
	/** @brief What is said when a player has reached a number of kills. */
	struct KillMessage final
	{
		uint kills = 0;
		std::wstring message;
	};

	/** @brief A title for players who have reached a number of kills. */
	struct KillTitle final
	{
		uint kills = 0;
		std::wstring title;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/kill_tracker.json"; }
		bool showNpcKills = false;
		bool showDamage = false;
		std::wstring damageMessage = L"%victim took most hull damage from %player, %percent%";
		std::vector<KillMessage> killStreakMessages = {
		    {5, L"%killer is on a killing spree!"}, {10, L"%killer has claimed %kills kills!"}, {15, L"%killer has slain %victim for kill %kills"}};
		std::vector<KillMessage> milestoneMessages = {{100, L"%killer has killed their 100th enemy!"},
		    {1000, L"%killer has killed their 1,000th enemy!"},
		    {10000, L"%killer has killed their 10,000th enemy!"}};
		std::vector<KillTitle> titles = {{1, L"Rookie"}, {25, L"Fighter"}, {100, L"Veteran"}, {500, L"Ace"}, {1000, L"Legend"}};
		TextStyle messageStyle = {MessageColor::Orange, MessageFormat::Normal};
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		std::array<std::array<float, MaxClientId + 1>, MaxClientId + 1> damageArray {};
		std::array<float, MaxClientId + 1> lastPlayerHealth {};
		ReturnCode returnCode = ReturnCode::Default;
		std::map<ClientId, uint> killStreaks;
	};
} // namespace Plugins::KillTracker
