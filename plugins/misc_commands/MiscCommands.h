#pragma once

#include <FLHook.hpp>

namespace Plugins::MiscCommands
{
	//! The struct that holds client info for this plugin
	struct MiscClientInfo
	{
		bool lightsOn = false;
		bool shieldsDown = false;
	};

	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/misc_commands.json"; }
		uint repDropCost = 0;
		bool enableDropRep = true;
		std::wstring stuckMessage = L"Attention! Stand Clear. Towing %player";
		std::wstring diceMessage = L"%player rolled %number of %max";
		std::wstring coinMessage = L"%player tosses %result";
		std::string smiteMusicId = "music_danger";
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;

		// Other fields
		ReturnCode returncode = ReturnCode::Default;

		//! The hash smite music.
		uint smiteMusicHash = 0;

		//! A map of client id to client data
		std::map<uint, MiscClientInfo> mapInfo;
	};
} // namespace Plugins::MiscCommands
