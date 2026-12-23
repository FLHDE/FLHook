#pragma once
#include <FLHook.hpp>
#include <plugin.h>
#include "Features/OfflineChanges.hpp"

namespace Plugins::Wardrobe
{
	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/wardrobe.json"; }
		//! A map containing the user friendly name of a head and it's actual name in the FL files
		std::map<std::string, std::string> heads = {{"ExampleHead", "ku_edo_head"}};
		//! A map containing the user friendly name of a body and it's actual name in the FL files
		std::map<std::string, std::string> bodies = {{"ExampleBody", "ku_edo_body"}};
	};

	//! Global data for this plugin
	struct Global final
	{
		ReturnCode returncode = ReturnCode::Default;
		std::unique_ptr<Config> config = nullptr;

		//! The changes of players who have not left the server yet
		OfflineChanges offlineChanges;
	};
} // namespace Plugins::Wardrobe
