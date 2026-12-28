#pragma once

#include <FLHook.hpp>

namespace Plugins::Template
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/template.json"; }

		bool overrideUserNumber = false;
		SETTING(overrideUserNumber, "Changes what the example command of the template shows.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::Template
