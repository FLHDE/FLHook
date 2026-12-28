#pragma once

#include <FLHook.hpp>

namespace Plugins::SpinProtection
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/spin_protection.json"; }

		float minimumMass = 180.0f;
		SETTING(minimumMass, "Only ships with at least this mass are protected. They also need twice the mass of the ship that hits them.");

		float strength = 1.0f;
		SETTING(strength, "How much of the push is taken back. 1 is all of it, and 0.5 is half of it.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::SpinProtection
