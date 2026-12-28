#pragma once
#include <FLHook.hpp>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace Plugins::StatusFile
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/status_file.json"; }

		std::string file = "EXPORTS/stats.json";
		SETTING(file, "Where the list of players who are online is saved, for example for a website. The folder is created if needed.", FilePath(), NotBlank());
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;

		Config config;
	};

	extern const std::unique_ptr<Global> global;
} // namespace Plugins::StatusFile
