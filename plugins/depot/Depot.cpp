/**
 * @date Jan, 2023
 * @author Lazrius
 * @defgroup Depot Depot
 * @brief
 * The Depot plugin allows players to deposit and withdraw various commodities and equipment on NPC stations, stored on internal SQL database.
 *
 * @paragraph cmds Player Commands
 * -depot [all] - lists equipment and commodities deposited, or all bases where there are any
 * -depot store [number] [count] - deposits equipment or commodities into the base depot, or lists what can be deposited
 * -depot withdraw <number> [count] - transfers equipment or commodities into your ship cargo hold
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "Depot.h"

namespace Plugins::Depot
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->blockedItems.clear();
		for (const auto& item : global->config.blockedItems)
			global->blockedItems.emplace_back(CreateID(item.c_str()));
		global->blockedBases.clear();
		for (const auto& base : global->config.blockedBases)
			global->blockedBases.emplace_back(CreateID(base.c_str()));
		CreateSqlTables();
	}

	/** @ingroup Depot
	 * @brief The items that a player can store. Their order gives them the numbers that /depot store shows and expects.
	 */
	std::vector<CARGO_INFO> GetStorableItems(uint client)
	{
		int _ = 0;
		const auto cargo = Hk::Player::EnumCargo(client, _);

		std::vector<CARGO_INFO> items;
		for (const auto& info : cargo.value())
		{
			// Mission items are left out, because they would be ordinary items after they have been withdrawn.
			if (info.bMounted || info.bMission || info.fStatus < 1.f)
				continue;

			items.emplace_back(info);
		}
		return items;
	}

	/** @ingroup Depot
	 * @brief Returns the base that the player is docked at. If they cannot use the depot there, tells them why and returns 0.
	 */
	uint GetDepotBase(ClientId client)
	{
		if (SqlHelpers::IsTemporary(global->sql))
		{
			PrintUserCmdText(client, L"The depot is not available.");
			return 0;
		}

		const auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return 0;
		}

		if (ClientInfo[client].iTradePartner)
		{
			PrintUserCmdText(client, L"You can't use the depot while trading.");
			return 0;
		}

		if (std::ranges::find(global->blockedBases, base.value()) != global->blockedBases.end())
		{
			PrintUserCmdText(client, L"There is no depot at this base.");
			return 0;
		}

		return base.value();
	}

	static void StoreItem(ClientId client, uint base, uint itemId, uint itemCount)
	{
		const auto items = GetStorableItems(client);
		if (itemId == 0 || itemId > items.size())
		{
			PrintUserCmdText(client, std::format(L"There is no number {} in the list. Type /depot store to see it.", itemId));
			return;
		}
		const auto& item = items[itemId - 1];
		if (itemCount > static_cast<uint>(item.iCount))
		{
			PrintUserCmdText(client, std::format(L"You only have {} of this.", item.iCount));
			return;
		}
		if (std::ranges::find(global->blockedItems, item.iArchId) != global->blockedItems.end())
		{
			PrintUserCmdText(client, L"This can't be stored.");
			return;
		}

		if (const uint cash = Hk::Player::GetCash(client).value(); cash < global->config.depositCost)
		{
			PrintUserCmdText(client, std::format(L"You need {} credits to store something.", ToMoneyStr(global->config.depositCost)));
			return;
		}

		const auto account = Hk::Client::GetAccountByClientID(client);
		const auto sqlBaseId = GetOrAddBase(base);
		const auto sqlPlayerId = GetOrAddPlayer(sqlBaseId, account);
		const auto depotItem = GetOrAddItem(item.iArchId, sqlPlayerId, itemCount);

		// Only after the database has been updated, so that nothing is lost if that fails.
		Hk::Player::RemoveCash(client, global->config.depositCost);
		Hk::Player::RemoveCargo(client, static_cast<ushort>(item.iId), itemCount);

		PrintUserCmdText(client, std::format(L"Stored {}. The depot now has {} of this.", itemCount, depotItem.quantity));

		Hk::Player::SaveChar(client);
	}

	static void ShowStorableItems(ClientId client)
	{
		int index = 0;
		for (const auto& info : GetStorableItems(client))
		{
			const auto* equip = Archetype::GetEquipment(info.iArchId);
			index++;
			PrintUserCmdText(client, std::format(L"{} = {} x {}", index, info.iCount, Hk::Message::GetWStringFromIdS(equip->iIdsName)));
		}

		PrintUserCmdText(client, index ? L"Type /depot store and a number to store something." : L"You have nothing that you could store.");
	}

	void UserCmdStoreItem(ClientId client, std::optional<uint> number, std::optional<uint> count)
	{
		const uint base = GetDepotBase(client);
		if (!base)
			return;

		if (number)
			StoreItem(client, base, *number, std::max(1u, count.value_or(1)));
		else
			ShowStorableItems(client);
	}

	enum class StoredWhere
	{
		All,
	};

	void UserCmdGetDepotItems(ClientId client, std::optional<StoredWhere> where)
	{
		const uint baseId = GetDepotBase(client);
		if (!baseId)
			return;

		const auto account = Hk::Client::GetAccountByClientID(client);
		const auto sqlBaseId = GetOrAddBase(baseId);
		const auto sqlPlayerId = GetOrAddPlayer(sqlBaseId, account);

		if (where == StoredWhere::All)
		{
			const auto baseMap = GetAllBases(account);
			if (baseMap.empty())
			{
				PrintUserCmdText(client, L"You have nothing in the depots.");
				return;
			}

			for (auto& i : baseMap)
			{
				const auto base = Universe::get_base(i.first);
				if (!base)
				{
					Console::ConWarn(std::format("Base {} no longer exists, but has items stored in the depot", i.first));
					continue;
				}
				const auto baseName = Hk::Message::GetWStringFromIdS(base->baseIdS);
				PrintUserCmdText(client, std::format(L"{}: {} {}", baseName, i.second.size(), i.second.size() == 1 ? L"kind of item" : L"kinds of items"));
			}
			return;
		}

		const auto itemList = GetAllItemsOnBase(sqlPlayerId, sqlBaseId);
		if (itemList.empty())
		{
			PrintUserCmdText(client, L"You have nothing in this depot. Type /depot store to see what you can store, or /depot all for the other bases.");
			return;
		}

		int index = 0;
		for (const auto& info : itemList)
		{
			// Skipped items still use up a number, as /depot withdraw counts them too.
			index++;
			const auto* equip = Archetype::GetEquipment(info.equipArchId);
			if (!equip)
			{
				Console::ConWarn(std::format("Item archetype {} no longer exists", info.equipArchId));
				continue;
			}
			PrintUserCmdText(client, std::format(L"{} = {} x {}", index, info.quantity, Hk::Message::GetWStringFromIdS(equip->iIdsName)));
		}
		PrintUserCmdText(client, L"Type /depot withdraw and a number to get something.");
	}

	void UserCmdWithdrawItem(ClientId client, uint itemId, std::optional<uint> count)
	{
		const uint base = GetDepotBase(client);
		if (!base)
			return;

		int remainingCargo = 0;
		const auto cargo = Hk::Player::EnumCargo(client, remainingCargo);

		const uint requestedCount = std::max(1u, count.value_or(1));

		if (const uint cash = Hk::Player::GetCash(client).value(); cash < global->config.withdrawCost)
		{
			PrintUserCmdText(client, std::format(L"You need {} credits to withdraw something.", ToMoneyStr(global->config.withdrawCost)));
			return;
		}

		const auto account = Hk::Client::GetAccountByClientID(client);
		const auto sqlBaseId = GetOrAddBase(base);
		const auto sqlPlayerId = GetOrAddPlayer(sqlBaseId, account);
		const auto itemList = GetAllItemsOnBase(sqlPlayerId, sqlBaseId);

		if (itemId == 0 || itemId > itemList.size())
		{
			PrintUserCmdText(client, std::format(L"There is no number {} in the list. Type /depot to see it.", itemId));
			return;
		}

		DepotItem depotItem = itemList.at(itemId - 1);

		const auto itemArch = Archetype::GetEquipment(depotItem.equipArchId);
		if (!itemArch)
		{
			Console::ConWarn("User tried to withdraw an item that no longer exists");
			PrintUserCmdText(client, L"This no longer exists on this server.");
			return;
		}

		const int64 itemCount = std::min<int64>(requestedCount, depotItem.quantity);

		int64 carriedCount = 0;
		for (const auto& info : cargo.value())
		{
			if (info.iArchId == depotItem.equipArchId && !info.bMounted)
				carriedCount += info.iCount;
		}

		if (const int64 limit = Hk::Player::GetCargoLimit(client, depotItem.equipArchId); itemCount > limit - carriedCount)
		{
			PrintUserCmdText(client, std::format(L"Your ship can only carry {} of this, and has {} on board.", limit, carriedCount));
			return;
		}

		if (itemArch->fVolume * static_cast<float>(itemCount) > std::floor(remainingCargo))
		{
			PrintUserCmdText(client, L"There is not enough room in your ship.");
			return;
		}

		const auto withdrawnQuantity = RemoveItem(depotItem.id, sqlPlayerId, itemCount);

		if (withdrawnQuantity == 0)
		{
			PrintUserCmdText(client, L"This is no longer in the depot.");
			return;
		}

		if (Hk::Player::AddCargo(client, depotItem.equipArchId, static_cast<int>(withdrawnQuantity), false).has_error())
		{
			GetOrAddItem(depotItem.equipArchId, sqlPlayerId, withdrawnQuantity);
			PrintUserCmdText(client, L"This did not work. It is still in the depot.");
			return;
		}
		Hk::Player::RemoveCash(client, global->config.withdrawCost);

		Hk::Player::SaveChar(client);

		PrintUserCmdText(client, std::format(L"Withdrew {} x {}.", withdrawnQuantity, Hk::Message::GetWStringFromIdS(itemArch->iIdsName)));
	}

	const std::vector commands = {
	    PlayerCommand(L"/depot", L"[all]", UserCmdGetDepotItems, L"Lists what you have stored at this base, or all bases where you have something."),
	    PlayerCommand(L"/depot store", L"[number] [count]", UserCmdStoreItem,
	        L"Stores cargo or equipment at this base, one if you type no count. Without a number, it lists what you can store."),
	    PlayerCommand(L"/depot withdraw", L"<number> [count]", UserCmdWithdrawItem,
	        L"Moves something from the depot to your ship, one if you type no count. The number is the one that /depot shows."),
	};

} // namespace Plugins::Depot

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::Depot;

REFL_AUTO(type(Config), field(blockedBases, AttrPick(GameList::Bases), AttrHelp("The depot can't be used on these bases.")),
    field(blockedItems, AttrPick(GameList::Goods), AttrHelp("These items can't be put into the depot.")),
    field(depositCost, AttrMin {0u}, AttrMax {100000u}, AttrHelp("What it costs to put one kind of item into the depot, in credits.")),
    field(withdrawCost, AttrMin {0u}, AttrMax {100000u}, AttrHelp("What it costs to take one kind of item out of the depot, in credits.")));

// Do things when the dll is loaded
BOOL WINAPI DllMain([[maybe_unused]] const HINSTANCE& hinstDLL, [[maybe_unused]] const DWORD fdwReason, [[maybe_unused]] const LPVOID& lpvReserved)
{
	return true;
}

// Functions to hook
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Depot");
	pi->shortName("depot");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->commands(&commands);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
}
