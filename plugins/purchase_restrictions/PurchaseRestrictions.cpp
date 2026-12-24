#include "PurchaseRestrictions.h"

namespace Plugins::PurchaseRestrictions
{
	const auto global = std::make_unique<Global>();

	/**
	 * @brief Writes to the log if a player has something that only cheaters would have.
	 * @param client The player.
	 * @param iGoodId The item.
	 * @param details Where it was seen.
	 */
	static void LogItemsOfInterest(ClientId& client, uint iGoodId, const std::string& details)
	{
		const auto iter = global->loggedItems.find(iGoodId);
		if (iter != global->loggedItems.end())
		{
			const auto charName = Hk::Client::GetCharacterNameByID(client);
			AddLog(LogType::Normal, LogLevel::Info, std::format("Item '{}' found in cargo of {} - {}", iter->second, wstos(charName.value()), details));
		}
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		const auto& config = global->config;

		global->loggedItems.clear();
		for (const auto& item : config.loggedItems)
			global->loggedItems[CreateID(item.c_str())] = item;

		global->unbuyableItems = CreateIDs(config.unbuyableItems);
		global->boundItems = CreateIDs(config.boundItems);

		global->itemRequirements.clear();
		for (const auto& [item, requirements] : config.itemRequirements)
			global->itemRequirements[CreateID(item.c_str())] = CreateIDs(requirements);

		global->shipRequirements.clear();
		for (const auto& [ship, requirements] : config.shipRequirements)
			global->shipRequirements[CreateID(ship.c_str())] = CreateIDs(requirements);
	}

	/**
	 * @brief Checks whether a player has mounted what they need to buy something.
	 * @param client The player.
	 * @param iGoodId The item or the ship.
	 * @param isShip Whether it is a ship.
	 * @return True if that is the case.
	 */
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

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
	}

	/**
	 * @brief Forgets that a purchase was refused, when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
	}

	/**
	 * @brief Forgets that a purchase was refused, when a player has docked.
	 * @param baseId The base.
	 * @param client The player.
	 */
	void BaseEnter([[maybe_unused]] const uint& baseId, ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
	}

	/**
	 * @brief Refuses a purchase. The client then still asks for the item and wants to pay, which has to be refused as well.
	 * @param client The player.
	 * @param message What the player is told.
	 */
	static void DenyPurchase(ClientId client, const std::wstring& message)
	{
		global->clientSuppressBuy[client] = true;
		global->returnCode = ReturnCode::SkipAll;
		pub::Player::SendNNMessage(client, pub::GetNicknameId("info_access_denied"));
		PrintUserCmdText(client, message);
	}

	/**
	 * @brief Refuses a purchase if the player does not have what they need for it.
	 * @param client The player.
	 * @param id The item or the ship.
	 * @param isShip Whether it is a ship.
	 */
	static void CheckRestrictions(ClientId client, uint id, bool isShip)
	{
		if (CheckIdEquipRestrictions(client, id, isShip))
			return;

		const auto charName = Hk::Client::GetCharacterNameByID(client);
		AddLog(LogType::Normal, LogLevel::Info, std::format("{} attempting to buy {} without correct Id", wstos(charName.value()), id));
		if (global->config.enforceRequirements)
			DenyPurchase(client, isShip ? global->config.shipMessage : global->config.itemMessage);
	}

	/**
	 * @brief Finds the ship that belongs to a good.
	 * @param goodId The ID of the good.
	 * @return The ship, or 0 if it is something else.
	 */
	static uint GetShipOfGood(uint goodId)
	{
		const GoodInfo* packageInfo = GoodList::find_by_id(goodId);
		if (!packageInfo || packageInfo->iType != 3)
			return 0;

		const GoodInfo* hullInfo = GoodList::find_by_id(packageInfo->iHullGoodId);
		return hullInfo && hullInfo->iType == 2 ? hullInfo->shipGoodId : 0;
	}

	/**
	 * @brief Checks whether an item is bound to its owner.
	 * @param item The item.
	 * @return True if that is the case.
	 */
	static bool IsBound(uint item)
	{
		return std::ranges::find(global->boundItems, item) != global->boundItems.end();
	}

	/**
	 * @brief Called when a player offers something in a trade. Ends the trade if it is bound to them.
	 * @param client The player.
	 * @param item The item.
	 */
	void AddTradeEquip(ClientId& client, const EquipDesc& item)
	{
		if (!IsBound(item.iArchId))
			return;

		global->returnCode = ReturnCode::SkipAll;
		Server.TerminateTrade(client, 0);
		PrintUserCmdText(client, global->config.boundMessage);
	}

	/**
	 * @brief Called when a player drops cargo. Keeps what is bound to them on board.
	 * @param client The player.
	 * @param jettison The cargo.
	 */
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
		PrintUserCmdText(client, global->config.boundMessage);
	}

	/**
	 * @brief Called when a player wants to buy something.
	 * @param gbi What is bought.
	 * @param client The player.
	 */
	void GFGoodBuy(struct SGFGoodBuyInfo const& gbi, ClientId& client)
	{
		global->clientSuppressBuy[client] = false;
		LogItemsOfInterest(client, gbi.iGoodId, "good-buy");

		if (std::ranges::find(global->unbuyableItems, gbi.iGoodId) != global->unbuyableItems.end())
		{
			DenyPurchase(client, global->config.itemMessage);
			return;
		}

		if (global->itemRequirements.contains(gbi.iGoodId))
			CheckRestrictions(client, gbi.iGoodId, false);
		else if (const uint ship = GetShipOfGood(gbi.iGoodId))
			CheckRestrictions(client, ship, true);
	}

	/**
	 * @brief Called when a client asks for an item. Refuses it if the purchase was refused.
	 * @param goodId The ID of the good.
	 * @param hardpoint Where it is mounted.
	 * @param count How many.
	 * @param status The condition of the item.
	 * @param mounted Whether it is mounted.
	 * @param client The player.
	 */
	void ReqAddItem(const uint& goodId, [[maybe_unused]] char const* hardpoint, [[maybe_unused]] const int& count, [[maybe_unused]] const float& status,
	    [[maybe_unused]] const bool& mounted, ClientId& client)
	{
		LogItemsOfInterest(client, goodId, "add-item");
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	/**
	 * @brief Called when a client wants to pay. Refuses it if the purchase was refused.
	 * @param moneyDiff The number of credits.
	 * @param client The player.
	 */
	void ReqChangeCash([[maybe_unused]] const int& moneyDiff, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->clientSuppressBuy[client] = false;
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	/**
	 * @brief Called when a client tells how many credits the player has. Refuses it if the purchase was refused.
	 * @param money The number of credits.
	 * @param client The player.
	 */
	void ReqSetCash([[maybe_unused]] const int& money, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	/**
	 * @brief Called when a client asks for the equipment of a new ship. Refuses it if the purchase was refused.
	 * @param eqDesc The equipment.
	 * @param client The player.
	 */
	void ReqEquipment([[maybe_unused]] class EquipDescList const& eqDesc, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	/**
	 * @brief Called when a client asks for a new ship. Refuses it if the purchase was refused.
	 * @param archId The type of the ship.
	 * @param client The player.
	 */
	void ReqShipArch([[maybe_unused]] const uint& archId, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->returnCode = ReturnCode::SkipAll;
		}
	}

	/**
	 * @brief Called when a client tells the condition of a new ship. Refuses it if the purchase was refused.
	 * @param status The condition.
	 * @param client The player.
	 */
	void ReqHullStatus([[maybe_unused]] const float& status, ClientId& client)
	{
		if (global->clientSuppressBuy[client])
		{
			global->clientSuppressBuy[client] = false;
			global->returnCode = ReturnCode::SkipAll;
		}
	}
} // namespace Plugins::PurchaseRestrictions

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

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Purchase Restrictions");
	pi->shortName("purchase_restrictions");
	pi->description(
	    "Players need an item in their ship to buy some equipment, goods or ships. Items can also be bound to a player, so that they can not be given away.");
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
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
