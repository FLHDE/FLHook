#pragma once

#include <FLHook.hpp>

namespace Plugins::PurchaseRestrictions
{
	/** @brief The settings of the plugin. */
	struct Config : Reflectable
	{
		std::string File() override { return "config/purchase_restrictions.json"; }
		std::vector<std::string> unbuyableItems = {"commodity_vips"};
		std::map<std::string, std::vector<std::string>> itemRequirements = {{"li_gun01_mark02", {"li_gun01_mark03"}}};
		std::map<std::string, std::vector<std::string>> shipRequirements = {{"li_fighter", {"li_gun01_mark03"}}};
		bool enforceRequirements = false;
		std::wstring itemMessage = L"You are not authorized to buy this item.";
		std::wstring shipMessage = L"You are not authorized to buy this ship.";
		std::vector<std::string> boundItems = {"li_gun01_mark03"};
		std::wstring boundMessage = L"This item belongs to you. You can't trade or jettison it.";
		std::vector<std::string> loggedItems = {"commodity_vips"};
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
