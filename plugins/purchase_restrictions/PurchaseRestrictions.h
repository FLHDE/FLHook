#pragma once

#include <FLHook.hpp>

namespace Plugins::PurchaseRestrictions
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/purchase_restrictions.json"; }

		std::vector<std::string> unbuyableItems = {"commodity_vips"};
		SETTING(unbuyableItems, "Nobody can buy these items.", Pick(GameList::Goods));

		std::map<std::string, std::vector<std::string>> itemRequirements = {{"li_gun01_mark02", {"li_gun01_mark03"}}};
		SETTING(itemRequirements, "These items are only for players who have at least one of the needed items mounted.",
		    Pick(GameList::Goods, GameList::Equipment), Columns("Item", "Needs"));

		std::map<std::string, std::vector<std::string>> shipRequirements = {{"li_fighter", {"li_gun01_mark03"}}};
		SETTING(shipRequirements, "These ships are only for players who have at least one of the needed items mounted.",
		    Pick(GameList::Ships, GameList::Equipment), Columns("Ship", "Needs"));

		bool enforceRequirements = false;
		SETTING(enforceRequirements, "Stops players who don't have what they need. Without this, it is only written to the log.");

		std::wstring itemMessage = L"You are not authorized to buy this item.";
		SETTING(itemMessage, "What players are told if they can't buy an item.");

		std::wstring shipMessage = L"You are not authorized to buy this ship.";
		SETTING(shipMessage, "What players are told if they can't buy a ship.");

		std::vector<std::string> boundItems = {"li_gun01_mark03"};
		SETTING(boundItems, "Players can't trade or jettison these items, for example if other items need them.", Pick(GameList::Goods));

		std::wstring boundMessage = L"This item belongs to you. You can't trade or jettison it.";
		SETTING(boundMessage, "What players are told if they try.");

		std::vector<std::string> loggedItems = {"commodity_vips"};
		SETTING(loggedItems, "It is written to the log when players get these items, for example to find cheaters.", Pick(GameList::Goods));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<ClientId, bool> clientSuppressBuy;

		std::vector<uint> unbuyableItems;
		std::vector<uint> boundItems;
		std::map<uint, std::string> loggedItems;
		std::map<uint, std::vector<uint>> itemRequirements;
		std::map<uint, std::vector<uint>> shipRequirements;
	};
} // namespace Plugins::PurchaseRestrictions
