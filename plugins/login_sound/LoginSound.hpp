#pragma once

#include <FLHook.hpp>

namespace Plugins::LoginSound
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/login_sound.json"; }

		std::vector<std::string> sounds = {"dx_s075x_03a03_or_pilot_03",
		    "dx_s032a_01a01_hvis_xtr_1",
		    "dx_s075x_03a01_or_pilot_01",
		    "dx_s075x_03a02_or_pilot_02",
		    "dx_s003x_0801_trent",
		    "dx_s003x_0802_trent",
		    "dx_s004x_1302_juni",
		    "dx_s009d_0101_trent",
		    "dx_s071c_0101_trent"};
		SETTING(sounds, "One of these is played when a player logs in.", Pick(GameList::Sounds));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		std::vector<uint> sounds;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::LoginSound
