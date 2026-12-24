#pragma once

#include <FLHook.hpp>

namespace Plugins::LoginSound
{
	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/login_sound.json"; }
		std::vector<std::string> sounds = {"dx_s075x_03a03_or_pilot_03", "dx_s003x_0801_trent", "dx_s004x_1302_juni"};
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		std::vector<uint> sounds;
		ReturnCode returncode = ReturnCode::Default;
	};
} // namespace Plugins::LoginSound
