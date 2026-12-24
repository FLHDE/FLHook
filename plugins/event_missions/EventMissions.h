#pragma once
#include <FLHook.hpp>

namespace Plugins::EventMissions
{
	//! Configurable fields for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/event_missions.json"; }

		//! A base needs to be sold a certain amount of a commodity.
		struct CargoMission : Reflectable
		{
			std::string base = "li01_01_base";
			std::string item = "commodity_gold";
			int amount = 99;

			// These are not in the file
			uint baseId = 0;
			uint itemId = 0;
		};

		//! A certain number of ships of a faction needs to be destroyed. Without a sector, the ships of the whole system count.
		struct NpcMission : Reflectable
		{
			std::string system = "li01";
			std::string sector = "D-6";
			std::string faction = "fc_lr_grp";
			int amount = 99;

			// These are not in the file
			uint systemId = 0;
			uint factionId = 0;
		};
		std::map<std::string, CargoMission> cargoMissions = {{"Example", {}}};
		std::map<std::string, NpcMission> npcMissions = {{"Example", {}}};
	};

	//! How much of each mission has been done. It has its own file, so that the settings can be edited while the server is running.
	struct Progress final : Reflectable
	{
		std::string File() override
		{
			char path[MAX_PATH];
			GetUserDataPath(path);
			return std::string(path) + "\\EventMissions.json";
		}

		std::map<std::string, int> cargoMissions;
		std::map<std::string, int> npcMissions;
	};

	struct Global final
	{
		// A return code to indicate to FLHook if we want the hook processing to
		// continue.
		ReturnCode returnCode = ReturnCode::Default;

		Config config;
		Progress progress;
	};
} // namespace Plugins::EventMissions
