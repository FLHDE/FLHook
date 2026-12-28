#pragma once
#include <FLHook.hpp>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>

namespace Plugins::ServerStatus
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/server_status.json"; }

		std::string file = "EXPORTS/stats.json";
		SETTING(file, "Where the list of players who are online is saved, for example for a website. The folder is created if needed.", FilePath(), NotBlank());

		std::string discordWebhook;
		SETTING(discordWebhook,
		    "The address of a webhook of Discord. The plugin writes a message into its channel, and updates it every minute. Everybody who knows the address "
		    "can "
		    "write there, so keep it secret. Nothing is sent if it is empty.");

		std::string discordTitle = "Server Status";
		SETTING(discordTitle, "The title of the message in Discord, for example the name of the server.", NotBlank());

		bool discordShowSystems = false;
		SETTING(discordShowSystems, "Also shows in Discord which system the players are in.");
	};

	/** @brief The message in Discord that is updated. It is in a file, so that there is no second one after the server was restarted. */
	struct DiscordMessage final : Reflectable
	{
		std::string File() override
		{
			char path[MAX_PATH];
			GetUserDataPath(path);
			return std::string(path) + "\\DiscordMessage.json";
		}

		std::string id;
		SETTING(id);
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;

		Config config;
		DiscordMessage discordMessage;
		std::future<Hk::Http::Answer> discordAnswer; // to what was sent last
		bool hasDiscordProblem = false;              // and an admin was told about it
		bool isDiscordOff = false;                   // until the settings are changed, because the webhook doesn't work
	};

	extern const std::unique_ptr<Global> global;

	/** @brief Updates the message in Discord, if there should be one. */
	void UpdateDiscord();

	/** @brief Shows in Discord that the server is offline. */
	void SayGoodbyeToDiscord();
} // namespace Plugins::ServerStatus
