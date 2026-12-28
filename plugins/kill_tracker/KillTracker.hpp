#pragma once

#include <FLHook.hpp>

namespace Plugins::KillTracker
{
	/** @brief What is said when a player has reached a number of kills. */
	struct KillMessage final
	{
		uint kills = 0;
		SETTING(kills, "The message is shown when the player has reached this number of kills.");

		std::wstring message;
		SETTING(message, "%killer, %victim and %kills are replaced.");
	};

	/** @brief A title for players who have reached a number of kills. */
	struct KillTitle final
	{
		uint kills = 0;
		SETTING(kills, "Players get the title when they have reached this number of kills.");

		std::wstring title;
		SETTING(title, "What /kills shows.");
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/kill_tracker.json"; }

		bool showNpcKills = false;
		SETTING(showNpcKills, "With /kills, players also see how many NPCs of each ship they have killed.");

		bool showDamage = false;
		SETTING(showDamage, "Tells everyone in the system who did the most damage when a player is killed.");

		std::wstring damageMessage = L"%victim took most hull damage from %player, %percent%";
		SETTING(damageMessage, "What they are told. %victim, %player, who did the most damage, and %percent are replaced.");

		std::vector<KillMessage> killStreakMessages = {
		    {5, L"%killer is on a killing spree!"}, {10, L"%killer has claimed %kills kills!"}, {15, L"%killer has slain %victim for kill %kills"}};
		SETTING(killStreakMessages, "Messages for kills without dying.");

		std::vector<KillMessage> milestoneMessages = {{100, L"%killer has killed their 100th enemy!"},
		    {1000, L"%killer has killed their 1,000th enemy!"},
		    {10000, L"%killer has killed their 10,000th enemy!"}};
		SETTING(milestoneMessages, "Messages for all kills of a player.");

		std::vector<KillTitle> titles = {{1, L"Rookie"}, {25, L"Fighter"}, {100, L"Veteran"}, {500, L"Ace"}, {1000, L"Legend"}};
		SETTING(titles, "Titles for all kills of a player. /kills shows the highest one that the player has reached.");

		TextStyle messageStyle = {MessageColor::Orange, MessageFormat::Normal};
		SETTING(messageStyle, "What all these messages look like.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		std::array<std::array<float, MAX_CLIENT_ID + 1>, MAX_CLIENT_ID + 1> damageArray {};
		std::array<float, MAX_CLIENT_ID + 1> lastPlayerHealth {};
		ReturnCode returnCode = ReturnCode::Default;
		std::map<ClientId, uint> killStreaks;
	};
} // namespace Plugins::KillTracker
