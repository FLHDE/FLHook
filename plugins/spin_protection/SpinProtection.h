#pragma once

#include <FLHook.hpp>

namespace Plugins::SpinProtection
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/spin_protection.json"; }

		float minimumMass = 180.0f;
		float strength = 1.0f;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::SpinProtection
