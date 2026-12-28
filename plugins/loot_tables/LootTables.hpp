#pragma once

#include <FLHook.hpp>

namespace Plugins::LootTables
{
	/** @brief Something that can be dropped. */
	struct Drop final : Reflectable
	{
		std::string item = "missile01_mark02_ammo";
		SETTING(item, "What is dropped. If this is empty, nothing is.", Pick(GameList::Goods));

		uint count = 3;
		SETTING(count, "How many of it are dropped.");

		uint weight = 2;
		SETTING(weight, "How likely this is, compared to the others in the table. With 2, it is twice as likely as with 1.");

		// This is not in the file
		uint itemId = 0;
	};

	/** @brief Which ships drop something, and what it can be. */
	struct LootTable final : Reflectable
	{
		std::string triggerItem = "missile01_mark02";
		SETTING(triggerItem, "Only ships with this on board drop something. If this is empty, all do.", Pick(GameList::Goods));

		bool fromPlayers = false;
		SETTING(fromPlayers, "Whether players drop this.");

		bool fromNpcs = false;
		SETTING(fromNpcs, "Whether NPCs drop this.");

		uint rolls = 5;
		SETTING(rolls, "How often something is picked from the table.");

		std::vector<Drop> drops = {Drop()};
		SETTING(drops, "What can be dropped, and how likely it is.");

		// This is not in the file
		uint triggerItemId = 0;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/loot_tables.json"; }

		std::string container = "lootcrate_ast_loot_metal";
		SETTING(container, "The container that floats in space with the loot.", Pick(GameList::Equipment));

		std::vector<LootTable> tables = {LootTable()};
		SETTING(tables, "What destroyed ships drop in addition to the loot of the game.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		uint container = 0;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::LootTables
