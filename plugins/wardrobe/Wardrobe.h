#pragma once
#include <FLHook.hpp>

namespace Plugins::Wardrobe
{
	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/wardrobe.json"; }
		std::map<std::string, std::string> heads = {{"edo", "ku_edo_head"}, {"trent", "benchmark_male_head"}};
		std::map<std::string, std::string> bodies = {{"edo", "ku_edo_body"}, {"journeyman", "pl_male1_journeyman_body"}};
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
