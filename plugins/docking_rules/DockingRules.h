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
		std::vector<std::string> gatesAndHoles;
		std::vector<std::wstring> tags;
		std::string item;
		ItemUse itemUse = ItemUse::Carry;
		int amount = 1;
		std::wstring message = L"You are not allowed to dock here.";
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
		std::array<Toll, MaxClientId + 1> tolls;
	};
} // namespace Plugins::DockingRules
