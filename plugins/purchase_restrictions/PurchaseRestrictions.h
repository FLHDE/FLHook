#pragma once

#include <FLHook.hpp>

namespace Plugins::PurchaseRestrictions
{
	//! Config data for this plugin
	struct Config : Reflectable
	{
		std::string File() override { return "config/purchase_restrictions.json"; }
		bool checkItemRestrictions = false;
		bool enforceItemRestrictions = false;
		std::wstring shipPurchaseDenied = L"You are not authorized to buy this ship.";
		std::wstring goodPurchaseDenied = L"You are not authorized to buy this item.";
		std::vector<std::string> itemsOfInterest = {"li_gun01_mark01"};
		std::vector<std::string> unbuyableItems = {"li_gun01_mark01"};
		std::map<std::string, std::vector<std::string>> goodItemRestrictions = {{"li_gun01_mark02", {"li_gun01_mark03"}}};
		std::map<std::string, std::vector<std::string>> shipItemRestrictions = {{"li_fighter", {"li_gun01_mark03"}}};
	};

	//! Global data for this plugin
	struct Global
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<ClientId, bool> clientSuppressBuy;

		std::vector<uint> unbuyableItemsHashed;
		std::map<uint, std::string> itemsOfInterestHashed;
		std::map<uint, std::vector<uint>> goodItemRestrictionsHashed;
		std::map<uint, std::vector<uint>> shipItemRestrictionsHashed;
	};
} // namespace Plugins::PurchaseRestrictions
