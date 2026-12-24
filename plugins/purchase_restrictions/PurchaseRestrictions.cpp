/**
 * @date Feb, 2010
 * @author Cannon. Ported by Raikkonen, Nen and Laz
 * @defgroup PurchaseRestrictions Purchase Restrictions
 * @brief
 * The Purchase Restrictions plugin restricts the purchase of equipment, goods and ships unless the player holds a certain item.
 * It also stops players from giving away items that are bound to them, so that they can't buy something for others.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * None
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
		const auto iter = global->loggedItems.find(iGoodId);
		if (iter != global->loggedItems.end())
		{
			const auto charName = Hk::Client::GetCharacterNameByID(client);
			AddLog(LogType::Normal, LogLevel::Info, std::format("Item '{}' found in cargo of {} - {}", iter->second, wstos(charName.value()), details));
		}
	}

	//! Load settings from json file
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();

		global->loggedItems.clear();
		for (const auto& item : config.loggedItems)
			global->loggedItems[CreateID(item.c_str())] = item;

		const auto toIds = [](const std::vector<std::string>& nicknames) {
			std::vector<uint> ids(nicknames.size());
			std::ranges::transform(nicknames, ids.begin(), [](const std::string& nickname) { return CreateID(nickname.c_str()); });
			return ids;
		};
		global->unbuyableItems = toIds(config.unbuyableItems);
		global->boundItems = toIds(config.boundItems);

		global->itemRequirements.clear();
		for (const auto& [item, requirements] : config.itemRequirements)
			global->itemRequirements[CreateID(item.c_str())] = toIds(requirements);

		global->shipRequirements.clear();
		for (const auto& [ship, requirements] : config.shipRequirements)
			global->shipRequirements[CreateID(ship.c_str())] = toIds(requirements);
		global->config = std::make_unique<Config>(config);
	}

	//! Check that this client is allowed to buy/mount this piece of equipment or ship Return true if the equipment is mounted to allow this good.
	bool CheckIdEquipRestrictions(ClientId client, uint iGoodId, bool isShip)
	{
		const auto& list = isShip ? global->shipRequirements : global->itemRequirements;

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
		if (global->config->enforceRequirements)
			DenyPurchase(client, isShip ? global->config->shipMessage : global->config->itemMessage);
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

	static bool IsBound(uint item)
	{
		return std::ranges::find(global->boundItems, item) != global->boundItems.end();
	}

	//! Ends a trade if a player offers something that is bound to them.
	void AddTradeEquip(ClientId& client, const EquipDesc& item)
	{
		if (!IsBound(item.iArchId))
			return;

		global->returnCode = ReturnCode::SkipAll;
		Server.TerminateTrade(client, 0);
		PrintUserCmdText(client, global->config->boundMessage);
	}

	//! Keeps items that are bound to the player on board.
	void JettisonCargo(ClientId& client, const XJettisonCargo& jettison)
	{
		if (global->boundItems.empty())
			return;

		int remainingHoldSize = 0;
		const auto cargoList = Hk::Player::EnumCargo(client, remainingHoldSize);
		if (cargoList.has_error())
			return;

		const auto item = std::ranges::find(cargoList.value(), jettison.iSlot, &CARGO_INFO::iId);
		if (item == cargoList.value().end() || !IsBound(item->iArchId))
			return;

		global->returnCode = ReturnCode::SkipAll;
		PrintUserCmdText(client, global->config->boundMessage);
	}

	//! Suppress the buying of goods.
	void GFGoodBuy(struct SGFGoodBuyInfo const& gbi, ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
		LogItemsOfInterest(client, gbi.iGoodId, "good-buy");

		if (std::ranges::find(global->unbuyableItems, gbi.iGoodId) != global->unbuyableItems.end())
		{
			DenyPurchase(client, global->config->itemMessage);
			return;
		}

		if (global->itemRequirements.contains(gbi.iGoodId))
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
REFL_AUTO(type(Config), field(unbuyableItems, AttrPick(GameList::Goods), AttrHelp("Nobody can buy these items.")),
    field(itemRequirements, AttrPick(GameList::Goods, GameList::Equipment), AttrColumns("Item", "Needs"),
        AttrHelp("These items are only for players who have at least one of the needed items mounted.")),
    field(shipRequirements, AttrPick(GameList::Ships, GameList::Equipment), AttrColumns("Ship", "Needs"),
        AttrHelp("These ships are only for players who have at least one of the needed items mounted.")),
    field(enforceRequirements, AttrHelp("Stops players who don't have what they need. Without this, it is only written to the log.")),
    field(itemMessage, AttrHelp("What players are told if they can't buy an item.")),
    field(shipMessage, AttrHelp("What players are told if they can't buy a ship.")),
    field(boundItems, AttrPick(GameList::Goods), AttrHelp("Players can't trade or jettison these items, for example if other items need them.")),
    field(boundMessage, AttrHelp("What players are told if they try.")),
    field(loggedItems, AttrPick(GameList::Goods), AttrHelp("It is written to the log when players get these items, for example to find cheaters.")));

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
	pi->emplaceHook(HookedCall::IServerImpl__AddTradeEquip, &AddTradeEquip);
	pi->emplaceHook(HookedCall::IServerImpl__JettisonCargo, &JettisonCargo);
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
