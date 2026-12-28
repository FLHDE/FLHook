#pragma once

#include <FLHook.hpp>

namespace Plugins::Crafting
{
	/** @brief What is needed to make something. */
	struct Recipe final : Reflectable
	{
		Recipe() = default;
		Recipe(std::map<std::string, int> parts, int amount) : parts(std::move(parts)), amount(amount) {}

		std::map<std::string, int> parts = {{"commodity_basic_alloys", 1}};
		SETTING(parts, "What is taken from the cargo hold of the player.", Pick(GameList::Goods), Columns("Part", "Amount"));

		int amount = 1;
		SETTING(amount, "How many of the item the player gets for these parts.", Min(1));
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/crafting.json"; }

		std::map<std::string, Recipe> recipes = {
		    {"ge_s_repair_01", Recipe({{"commodity_basic_alloys", 1}, {"commodity_engine_components", 1}}, 10)},
		    {"li_gun01_mark03", Recipe({{"li_gun01_mark02", 1}, {"commodity_diamonds", 5}}, 1)},
		};
		SETTING(recipes, "What players can make with /craft, and from what.", Pick(GameList::Goods), Columns("Item"));
	};

	/** @brief A recipe with the IDs of the items instead of their nicknames. */
	struct Product final
	{
		uint item = 0;
		int amount = 1;
		std::vector<std::pair<uint, int>> parts;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		std::vector<Product> products; // their order gives them the numbers that /craft shows
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::Crafting
