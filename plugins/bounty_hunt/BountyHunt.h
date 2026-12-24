#pragma once

// Included
#include <FLHook.hpp>

namespace Plugins::BountyHunt
{
	//! Structs
	struct BountyHunt
	{
		uint targetId = 0;
		std::wstring target;
		std::wstring initiator;
		int cash = 0;
		mstime end = 0;
	};

	//! Configurable fields for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/bounty_hunt.json"; }
		bool enableBountyHunt = true;
		int levelProtect = 0;
		uint minimalHuntTime = 1;
		uint maximumHuntTime = 240;
		uint defaultHuntTime = 30;
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
		std::vector<BountyHunt> bountyHunt;
	};
} // namespace Plugins::BountyHunt
