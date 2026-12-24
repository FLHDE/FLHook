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
		std::wstring stuckMessage = L"Attention! Stand Clear. Towing %player";
		std::wstring diceMessage = L"%player rolled %number of %max";
		std::wstring coinMessage = L"%player tosses %result";
		std::string smiteMusic = "music_danger";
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
