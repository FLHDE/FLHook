#pragma once
#include <FLHook.hpp>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace Plugins::ServerStatus
{
	struct Config : Reflectable
	{
		std::string File() override { return "config/server_status.json"; }
		std::string file = "EXPORTS/stats.json";
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returncode = ReturnCode::Default;

		Config config;
		//! A map containing a shipId and the user friendly name
		std::map<ShipId, std::wstring> Ships;
	};
} // namespace Plugins::ServerStatus
