#pragma once

#include <FLHook.hpp>

namespace Plugins::SpinProtection
{
	//! Config data for this plugin
	struct Config : Reflectable
	{
		float spinProtectionMass = 180.0f;
		float spinImpulseMultiplier = -1.0f;

		//! File location of the json config file
		std::string File() override { return "config/spin_protection.json"; }
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::SpinProtection
