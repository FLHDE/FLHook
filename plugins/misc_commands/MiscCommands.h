#pragma once

#include <FLHook.hpp>

namespace Plugins::MiscCommands
{
	/** @brief What is known about a player. */
	struct MiscClientInfo
	{
		bool lightsOn = false;
		bool shieldsDown = false;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/misc_commands.json"; }

		uint dropRepCost = 0;
		SETTING(dropRepCost, "What this costs, in credits.");

		std::wstring stuckMessage = L"Attention! Stand Clear. Towing %player";
		SETTING(stuckMessage, "What players nearby are told when someone uses /stuck. %player is replaced with the name.");

		std::wstring diceMessage = L"%player rolled %number of %max";
		SETTING(diceMessage, "What players nearby are told when someone uses /dice. %player, %number and %max are replaced.");

		std::wstring coinMessage = L"%player tosses %result";
		SETTING(coinMessage, "What players nearby are told when someone uses /coin. %player and %result are replaced.");

		std::string smiteMusic = "music_danger";
		SETTING(smiteMusic, "The music that is played when an admin uses .smiteall.", Pick(GameList::Sounds));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;

		ReturnCode returnCode = ReturnCode::Default;

		uint smiteMusicHash = 0;

		std::map<uint, MiscClientInfo> mapInfo;
	};
} // namespace Plugins::MiscCommands
