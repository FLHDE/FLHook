#pragma once

#include <FLHook.hpp>

namespace Plugins::DockingRules
{
	/** @brief What a player has to do with the item of a rule. */
	enum class ItemUse
	{
		Mount,
		Carry,
		Pay,
	};

	/** @brief Who can use some bases, gates and holes. */
	struct Rule final : Reflectable
	{
		std::vector<std::string> bases;
		SETTING(bases, "The rule is for all ways to dock at these bases.", Pick(GameList::Bases));

		std::vector<std::string> gatesAndHoles;
		SETTING(gatesAndHoles, "The rule is for these jump gates and jump holes.", Pick(GameList::Jumps));

		std::vector<std::wstring> tags;
		SETTING(tags, "Players with one of these in their name can always dock, for example [LN]. Small and large letters matter.");

		std::string item;
		SETTING(item, "Players without a tag need this item. If it is empty, only players with a tag can dock.", Pick(GameList::Goods));

		ItemUse itemUse = ItemUse::Carry;
		SETTING(itemUse, "What players have to do with the item. If they pay it, it is gone after docking.", Title("Players have to"));

		int amount = 1;
		SETTING(amount, "How many of the item players have to carry or pay.", Min(1));

		std::wstring message = L"You are not allowed to dock here.";
		SETTING(message, "What the others are told. %amount and %item are replaced.");
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/docking_rules.json"; }

		Config()
		{
			Rule members;
			members.bases = {"intro1_base"};
			members.tags = {L"[LN]"};
			members.message = L"Only members of the Liberty Navy can dock here.";

			Rule toll;
			toll.gatesAndHoles = {"Hi01_to_Ew01_hole"};
			toll.item = "commodity_h_fuel";
			toll.itemUse = ItemUse::Pay;
			toll.amount = 5;
			toll.message = L"You need %amount %item to go through this jump hole.";
			rules = {members, toll};
		}

		std::vector<Rule> rules;
		SETTING(rules, "Who can use which bases, gates and holes. Everything that is in no rule is open to everyone.");
	};

	/** @brief What a player has paid for docking that has not begun yet. */
	struct Toll final
	{
		uint target = 0; // 0 if nothing was paid
		uint item = 0;
		int amount = 0;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, const Rule*> rules; // by the base, or by the gate or hole
		std::array<Toll, MAX_CLIENT_ID + 1> tolls;
	};
} // namespace Plugins::DockingRules
