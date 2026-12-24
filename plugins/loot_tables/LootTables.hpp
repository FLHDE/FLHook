#pragma once

#include <FLHook.hpp>

namespace Plugins::LootTables
{
	//! Something that can be dropped
	struct Drop final : Reflectable
	{
		std::string item = "missile01_mark02_ammo";
		uint count = 3;
		uint weight = 2;

		// This is not in the file
		uint itemId = 0;
	};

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

	// Loadable json configuration
	struct Config final : Reflectable
	{
		// What json file to use / write to
		std::string File() override { return "config/loot_tables.json"; }
		std::string container = "lootcrate_ast_loot_metal";
		std::vector<LootTable> tables = {LootTable()};
	};

	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		uint container = 0;
		ReturnCode returncode = ReturnCode::Default;
	};
} // namespace Plugins::LootTables
