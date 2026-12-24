#pragma once

#include <FLHook.hpp>

namespace Plugins::SpinProtection
{
	struct Config : Reflectable
	{
		//! File location of the json config file
		std::string File() override { return "config/spin_protection.json"; }

		float minimumMass = 180.0f;
		float strength = 1.0f;
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::SpinProtection
