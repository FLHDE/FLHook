#pragma once
#include <FLHook.hpp>

namespace Plugins::CommunityGoals
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/community_goals.json"; }

		/** @brief A base has to get some amount of a good. */
		struct CargoGoal : Reflectable
		{
			std::string base = "li01_01_base";
			SETTING(base, "Where the cargo has to be brought.", Pick(GameList::Bases));

			std::string item = "commodity_gold";
			SETTING(item, "What has to be brought.", Pick(GameList::Goods));

			int amount = 99;
			SETTING(amount, "How much of it all players together have to bring.");

			// These are not in the file
			uint baseId = 0;
			uint itemId = 0;
		};

		/** @brief Some ships of a faction have to be destroyed. Without a sector, the ships of the whole system count. */
		struct NpcGoal : Reflectable
		{
			std::string system = "li01";
			SETTING(system, "Where the ships have to be destroyed.", Pick(GameList::Systems));

			std::string sector = "D-6";
			SETTING(sector, "The sector in the system, for example D-6. If this is empty, the whole system counts.");

			std::string faction = "fc_lr_grp";
			SETTING(faction, "The faction of the ships.", Pick(GameList::Factions));

			int amount = 99;
			SETTING(amount, "How many of them all players together have to destroy.");

			// These are not in the file
			uint systemId = 0;
			uint factionId = 0;
		};

		std::map<std::string, CargoGoal> cargoGoals = {{"Example", {}}};
		SETTING(cargoGoals, "Goals to bring cargo to a base. One with the name Example is ignored.", Columns("Goal"));

		std::map<std::string, NpcGoal> npcGoals = {{"Example", {}}};
		SETTING(npcGoals, "Goals to destroy ships of a faction. One with the name Example is ignored.", Columns("Goal"));
	};

	/** @brief How far the players are with each goal. It has its own file, so that the settings can be edited while the server is running. */
	struct Progress final : Reflectable
	{
		std::string File() override
		{
			char path[MAX_PATH];
			GetUserDataPath(path);
			return std::string(path) + "\\CommunityGoals.json";
		}

		std::map<std::string, int> cargoGoals;
		SETTING(cargoGoals);
		std::map<std::string, int> npcGoals;
		SETTING(npcGoals);
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;

		Config config;
		Progress progress;
	};
} // namespace Plugins::CommunityGoals
