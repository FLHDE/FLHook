/**
 * @date Feb, 2010
 * @author Cannon. Ported by Raikkonen, Nen and Laz
 * @defgroup PurchaseRestrictions Purchase Restrictions
 * @brief
 * The Purchase Restrictions plugin restricts the purchase of equipment, goods and ships unless the player holds a certain item.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *    "checkItemRestrictions": false,
 *    "enforceItemRestrictions": false,
 *    "goodItemRestrictions": {
 *        "li_gun01_mark02": [
 *            "li_gun01_mark03"
 *        ]
 *    },
 *    "goodPurchaseDenied": "You are not authorized to buy this item.",
 *    "itemsOfInterest": [
 *        "li_gun01_mark01"
 *    ],
 *    "shipItemRestrictions": {
 *        "li_fighter": [
 *            "li_gun01_mark03"
 *        ]
 *    },
 *    "shipPurchaseDenied": "You are not authorized to buy this ship.",
 *    "unbuyableItems": [
 *        "li_gun01_mark01"
 *    ]
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "PurchaseRestrictions.h"

namespace Plugins::PurchaseRestrictions
{
	const auto global = std::make_unique<Global>();

	//! Log items of interest so we can see what cargo cheats people are using.
	static void LogItemsOfInterest(ClientId& client, uint iGoodId, const std::string& details)
	{
		const auto iter = global->itemsOfInterestHashed.find(iGoodId);
		if (iter != global->itemsOfInterestHashed.end())
		{
			const auto charName = Hk::Client::GetCharacterNameByID(client);
			AddLog(LogType::Normal, LogLevel::Info, std::format("Item '{}' found in cargo of {} - {}", iter->second, wstos(charName.value()), details));
		}
	}

	//! Load settings from json file
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();

		for (const auto& str : config.itemsOfInterest)
		{
			global->itemsOfInterestHashed[CreateID(str.c_str())] = str;
		}

		for (const auto& str : config.unbuyableItems)
		{
			global->unbuyableItemsHashed.emplace_back(CreateID(str.c_str()));
		}

		for (const auto& [key, value] : config.goodItemRestrictions)
		{
			auto& map = global->goodItemRestrictionsHashed[CreateID(key.c_str())] = {};
			for (const auto& i : value)
				map.emplace_back(CreateID(i.c_str()));
		}

		for (const auto& [key, value] : config.shipItemRestrictions)
		{
			auto& map = global->shipItemRestrictionsHashed[CreateID(key.c_str())] = {};
			for (const auto& i : value)
				map.emplace_back(CreateID(i.c_str()));
		}
		global->config = std::make_unique<Config>(config);
	}

	//! Check that this client is allowed to buy/mount this piece of equipment or ship Return true if the equipment is mounted to allow this good.
	bool CheckIdEquipRestrictions(ClientId client, uint iGoodId, bool isShip)
	{
		const auto& list = isShip ? global->shipItemRestrictionsHashed : global->goodItemRestrictionsHashed;

		const auto validItem = list.find(iGoodId);
		if (validItem == list.end())
			return true;

		int remainingHoldSize = 0;
		const auto cargoList = Hk::Player::EnumCargo(client, remainingHoldSize);
		return std::ranges::any_of(cargoList.value(),
		    [validItem](const CARGO_INFO& cargo) { return cargo.bMounted && std::ranges::find(validItem->second, cargo.iArchId) != validItem->second.end(); });
	}

	//! Clear Client Info hook
	void ClearClientInfo(ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
	}

	//! PlayerLaunch hook
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
	}

	//! Base Enter hook
	void BaseEnter([[maybe_unused]] const uint& baseId, ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
	}

	static void DenyPurchase(ClientId client, const std::wstring& message)
	{
		global->clientSuppressBuy[client] = true;
		global->returnCode = ReturnCode::SkipAll;
		pub::Player::SendNNMessage(client, pub::GetNicknameId("info_access_denied"));
		PrintUserCmdText(client, message);
	}

	//! Check restrictions for the Id that a player has.
	static void CheckRestrictions(ClientId client, uint id, bool isShip)
	{
		if (CheckIdEquipRestrictions(client, id, isShip))
			return;

		const auto charName = Hk::Client::GetCharacterNameByID(client);
		AddLog(LogType::Normal, LogLevel::Info, std::format("{} attempting to buy {} without correct Id", wstos(charName.value()), id));
		if (global->config->enforceItemRestrictions)
			DenyPurchase(client, isShip ? global->config->shipPurchaseDenied : global->config->goodPurchaseDenied);
	}

	//! The ship that belongs to a good, or 0 if it is something else.
	static uint GetShipOfGood(uint goodId)
	{
		const GoodInfo* packageInfo = GoodList::find_by_id(goodId);
		if (!packageInfo || packageInfo->iType != 3)
			return 0;

		const GoodInfo* hullInfo = GoodList::find_by_id(packageInfo->iHullGoodId);
		return hullInfo && hullInfo->iType == 2 ? hullInfo->shipGoodId : 0;
	}

	//! Suppress the buying of goods.
	void GFGoodBuy(struct SGFGoodBuyInfo const& gbi, ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
		LogItemsOfInterest(client, gbi.iGoodId, "good-buy");

		if (std::ranges::find(global->unbuyableItemsHashed, gbi.iGoodId) != global->unbuyableItemsHashed.end())
		{
			DenyPurchase(client, global->config->goodPurchaseDenied);
			return;
		}

		if (!global->config->checkItemRestrictions)
			return;

		if (global->goodItemRestrictionsHashed.contains(gbi.iGoodId))
			CheckRestrictions(client, gbi.iGoodId, false);
		else if (const uint ship = GetShipOfGood(gbi.iGoodId))
			CheckRestrictions(client, ship, true);
	}

	//!  Suppress the buying of goods.
	void ReqAddItem(const uint& goodId, [[maybe_unused]] char const* hardpoint, [[maybe_unused]] const int& count, [[maybe_unused]] const float& status,
	    [[maybe_unused]] const bool& mounted, ClientId& client)
	{
		LogItemsOfInterest(client, goodId, "add-item");
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	//!  Suppress the buying of goods.
	void ReqChangeCash([[maybe_unused]] const int& moneyDiff, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->clientSuppressBuy[client] = false;
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	//!  Suppress ship purchases
	void ReqSetCash([[maybe_unused]] const int& money, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	//!  Suppress ship purchases
	void ReqEquipment([[maybe_unused]] class EquipDescList const& eqDesc, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	//!  Suppress ship purchases
	void ReqShipArch([[maybe_unused]] const uint& archId, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	//!  Suppress ship purchases
	void ReqHullStatus([[maybe_unused]] const float& status, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->clientSuppressBuy[client] = false;
			global->returnCode = ReturnCode::SkipAll;
		}
	}
} // namespace Plugins::PurchaseRestrictions

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::PurchaseRestrictions;
REFL_AUTO(type(Config), field(checkItemRestrictions, AttrHelp("Checks whether players have what they need to buy something, and writes it to the log if not.")),
    field(enforceItemRestrictions, AttrHelp("Also stops them from buying it.")),
    field(shipPurchaseDenied, AttrHelp("What players are told if they can't buy a ship.")),
    field(goodPurchaseDenied, AttrHelp("What players are told if they can't buy an item.")),
    field(itemsOfInterest, AttrPick(GameList::Goods), AttrHelp("It is written to the log when players trade these items.")),
    field(unbuyableItems, AttrPick(GameList::Goods), AttrHelp("Nobody can buy these items.")),
    field(goodItemRestrictions, AttrPick(GameList::Goods, GameList::Equipment),
        AttrHelp("Items that can only be bought by players who have one of the listed items mounted.")),
    field(shipItemRestrictions, AttrPick(GameList::Goods, GameList::Equipment),
        AttrHelp("Ships that can only be bought by players who have one of the listed items mounted.")));

DefaultDllMainSettings(LoadSettings);

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Purchase Restrictions");
	pi->shortName("purchase_restrictions");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__GFGoodBuy, &GFGoodBuy);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__ReqAddItem, &ReqAddItem);
	pi->emplaceHook(HookedCall::IServerImpl__ReqChangeCash, &ReqChangeCash);
	pi->emplaceHook(HookedCall::IServerImpl__ReqEquipment, &ReqEquipment);
	pi->emplaceHook(HookedCall::IServerImpl__ReqHullStatus, &ReqHullStatus);
	pi->emplaceHook(HookedCall::IServerImpl__ReqSetCash, &ReqSetCash);
	pi->emplaceHook(HookedCall::IServerImpl__ReqShipArch, &ReqShipArch);
}
