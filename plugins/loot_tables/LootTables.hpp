#pragma once

#include <FLHook.hpp>

namespace Plugins::LootTables
{
	/** @brief Something that can be dropped. */
	struct Drop final : Reflectable
	{
		std::string item = "missile01_mark02_ammo";
		uint count = 3;
		uint weight = 2;

		// This is not in the file
		uint itemId = 0;
	};

	/** @brief Which ships drop something, and what it can be. */
	struct LootTable final : Reflectable
	{
		std::string triggerItem = "missile01_mark02";
		bool fromPlayers = false;
		bool fromNpcs = false;
		uint rolls = 5;
		std::vector<Drop> drops = {Drop()};

		// This is not in the file
		uint triggerItemId = 0;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/loot_tables.json"; }
		std::string container = "lootcrate_ast_loot_metal";
		std::vector<LootTable> tables = {LootTable()};
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		uint container = 0;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::LootTables
