/**
 * @date Jan, 2023
 * @author Lazrius
 * @defgroup Depot Depot
 * @brief
 * The Depot plugin allows players to deposit and withdraw various commodities and equipment on NPC stations, stored on internal SQL database.
 *
 * @paragraph cmds Player Commands
 * -depot store <ID> <count> - deposits specified equipment or commodity into the base depot
 * -depot list - lists unmounted equipment and commodities avalable for deposit
 * -depot withdraw <ID> <count> - transfers specified equipment or commodity into your ship cargo hold
 * -depot liststored - lists equipment and commodities deposited
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "costPerStackStore": 100,
 *     "costPerStackWithdraw": 50,
 *     "restrictedBases": ["Li01_01_base", "Li01_02_base"],
 *     "restrictedItems": ["li_gun01_mark01","li_gun01_mark02"]
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "Depot.h"
#include <Tools/Serialization/Attributes.hpp>

namespace Plugins::Depot
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		for (const auto& i : global->config.restrictedItems)
		{
			global->config.restrictedItemsHashed.emplace_back(CreateID(i.c_str()));
		}
		for (const auto& i : global->config.restrictedBases)
		{
			global->config.restrictedBasesHashed.emplace_back(CreateID(i.c_str()));
		}
		CreateSqlTables();
	}

	/** @ingroup Depot
	 * @brief The items that a player can store. Their order gives them the numbers that /depot list shows and /depot store expects.
	 */
	std::vector<CARGO_INFO> GetStorableItems(uint client)
	{
		int _;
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
	 * @brief How many of an item a ship may have on board. Nanobots, shield batteries and ammo take up no cargo space, and the server accepts
	 * any amount of them when it adds cargo, so without this a player could withdraw thousands at once.
	 */
	int64 GetItemLimit(uint client, const Archetype::Equipment* item)
	{
		const auto* ship = Archetype::GetShip(Players[client].shipArchetype);
		switch (item->get_class_type())
		{
			case Archetype::REPAIR_KIT:
				return ship ? ship->iMaxNanobots : 0;
			case Archetype::SHIELD_BATTERY:
				return ship ? ship->iMaxShieldBats : 0;
			case Archetype::MUNITION:
			case Archetype::MINE:
			case Archetype::COUNTER_MEASURE:
				return MAX_PLAYER_AMMO;
			default:
				return std::numeric_limits<int64>::max();
		}
	}

	void UserCmdStoreItem(uint client, const std::wstring& param, uint base)
	{
		// This is a generated number to allow players to select the item they want to store.
		const uint databaseItemId = ToUInt(GetParam(param, ' ', 1));

		if (!databaseItemId)
		{
			PrintUserCmdText(client, L"Error Invalid Item Number");
			return;
		}

		const auto items = GetStorableItems(client);
		const uint itemCount = std::max(1u, ToUInt(GetParam(param, ' ', 2)));

		if (databaseItemId > items.size())
		{
			PrintUserCmdText(client, L"Error Invalid Item Number");
			return;
		}
		const auto& item = items[databaseItemId - 1];
		if (itemCount > static_cast<uint>(item.iCount))
		{
			PrintUserCmdText(client, L"Error Invalid Item Quantity");
			return;
		}
		if (std::ranges::find(global->config.restrictedItemsHashed, item.iArchId) != global->config.restrictedItemsHashed.end())
		{
			PrintUserCmdText(client, L"Error: This item is restricted from being stored.");
			return;
		}

		if (const uint cash = Hk::Player::GetCash(client).value(); cash < global->config.costPerStackStore)
		{
			PrintUserCmdText(
			    client, std::format(L"Not enough credits. The fee for storing items at this station is {} credits.", global->config.costPerStackStore));
			return;
		}

		const auto account = Hk::Client::GetAccountByClientID(client);
		const auto sqlBaseId = GetOrAddBase(base);
		const auto sqlPlayerId = GetOrAddPlayer(sqlBaseId, account);
		const auto depotItem = GetOrAddItem(item.iArchId, sqlPlayerId, itemCount);

		// Only after the database has been updated, so that nothing is lost if that fails.
		Hk::Player::RemoveCash(client, global->config.costPerStackStore);
		Hk::Player::RemoveCargo(client, item.iId, itemCount);

		PrintUserCmdText(client, std::format(L"Successfully stored {} item(s) for a total of {}", itemCount, depotItem.quantity, depotItem.id));

		Hk::Player::SaveChar(client);
	}

	void UserCmdGetItems(uint client, [[maybe_unused]] const std::wstring& param, [[maybe_unused]] uint base)
	{
		int index = 0;
		for (const auto& info : GetStorableItems(client))
		{
			const auto* equip = Archetype::GetEquipment(info.iArchId);
			index++;
			PrintUserCmdText(client, std::format(L"{}) {} x{}", index, Hk::Message::GetWStringFromIdS(equip->iIdsName), info.iCount));
		}
	}

	void UserCmdGetDepotItems(uint client, const std::wstring& param, uint baseId)
	{
		const auto account = Hk::Client::GetAccountByClientID(client);
		const auto sqlBaseId = GetOrAddBase(baseId);
		const auto sqlPlayerId = GetOrAddPlayer(sqlBaseId, account);

		const auto paramCheck = GetParam(param, ' ', 1);
		if (paramCheck == L"all")
		{
			const auto baseMap = GetAllBases(account);
			if (baseMap.empty())
			{
				PrintUserCmdText(client, L"You have no items stored anywhere.");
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
				PrintUserCmdText(client, std::format(L"{} : {} item(s)", baseName, i.second.size()));
			}
			return;
		}

		const auto itemList = GetAllItemsOnBase(sqlPlayerId, sqlBaseId);
		if (itemList.empty())
		{
			PrintUserCmdText(client, L"You have no items stored at this depot.");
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
			PrintUserCmdText(client, std::format(L"{}) {} x{}", index, Hk::Message::GetWStringFromIdS(equip->iIdsName), info.quantity));
		}
	}

	void UserCmdWithdrawItem(uint client, const std::wstring& param, uint base)
	{
		// This is a generated number to allow players to select the item they want to store.
		const uint itemId = ToInt(GetParam(param, ' ', 1));

		if (!itemId)
		{
			PrintUserCmdText(client, L"Error Invalid Item Number");
			return;
		}

		int remainingCargo;
		const auto cargo = Hk::Player::EnumCargo(client, remainingCargo);

		const int requestedCount = std::max(1, ToInt(GetParam(param, ' ', 2)));

		if (const uint cash = Hk::Player::GetCash(client).value(); cash < global->config.costPerStackWithdraw)
		{
			PrintUserCmdText(
			    client, std::format(L"Not enough credits. The fee for withdrawing items at this station is {} credits.", global->config.costPerStackWithdraw));
			return;
		}

		const auto account = Hk::Client::GetAccountByClientID(client);
		const auto sqlBaseId = GetOrAddBase(base);
		const auto sqlPlayerId = GetOrAddPlayer(sqlBaseId, account);
		const auto itemList = GetAllItemsOnBase(sqlPlayerId, sqlBaseId);

		if (itemId > itemList.size())
		{
			PrintUserCmdText(client, L"Error Invalid Item Number");
			return;
		}

		DepotItem depotItem = itemList.at(itemId - 1);

		const auto itemArch = Archetype::GetEquipment(depotItem.equipArchId);
		if (!itemArch)
		{
			Console::ConWarn("User tried to withdraw an item that no longer exists");
			PrintUserCmdText(client, L"Internal server error. Item does not exist.");
			return;
		}

		const int64 itemCount = std::min<int64>(requestedCount, depotItem.quantity);

		int64 carriedCount = 0;
		for (const auto& info : cargo.value())
		{
			if (info.iArchId == depotItem.equipArchId && !info.bMounted)
				carriedCount += info.iCount;
		}

		if (const int64 limit = GetItemLimit(client, itemArch); itemCount > limit - carriedCount)
		{
			PrintUserCmdText(
			    client, std::format(L"Withdraw request denied. Your ship can only carry {} of this item, and has {} on board.", limit, carriedCount));
			return;
		}

		if (itemArch->fVolume * static_cast<float>(itemCount) > std::floor(remainingCargo))
		{
			PrintUserCmdText(client, L"Withdraw request denied. Your ship cannot accomodate cargo of this size");
			return;
		}

		const auto withdrawnQuantity = RemoveItem(depotItem.id, sqlPlayerId, itemCount);

		if (withdrawnQuantity == 0)
		{
			PrintUserCmdText(client, L"Invalid item Id");
			return;
		}

		if (Hk::Player::AddCargo(client, depotItem.equipArchId, static_cast<int>(withdrawnQuantity), false).has_error())
		{
			GetOrAddItem(depotItem.equipArchId, sqlPlayerId, withdrawnQuantity);
			PrintUserCmdText(client, L"Internal server error. The item could not be withdrawn and is still in the depot.");
			return;
		}
		Hk::Player::RemoveCash(client, global->config.costPerStackWithdraw);

		Hk::Player::SaveChar(client);

		PrintUserCmdText(client,
		    std::format(L"Successfully withdrawn Item: {} x{}", Hk::Message::GetWStringFromIdS(itemArch->iIdsName), std::to_wstring(withdrawnQuantity)));
	}

	void UserCmdDepot(ClientId& client, const std::wstring& param)
	{
		if (SqlHelpers::IsTemporary(global->sql))
		{
			PrintUserCmdText(client, L"Error: The depot is unavailable.");
			return;
		}

		const std::wstring cmd = GetParam(param, ' ', 0);
		if (cmd.empty())
		{
			PrintUserCmdText(client,
			    L"Usage: /depot store <itemId> <count> : Stores the item number from /depot list and the count if it is a stackable item such as "
			    L"goods.\n"
			    L"Usage: /depot list :Lists any cargo or unmounted equipment that you may store in this base's depot.\n"
			    L"Usage: /depot withdraw <itemId> <count> : Withdraws the item number listed from /depot liststored and the amount and places it in "
			    L"your cargo.\n"
			    L"Usage: /depot liststored [all]: Lists the stored items you have in this base's depot. Stating all will show all bases you have items "
			    L"on.");
			return;
		}

		auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
		{
			PrintUserCmdText(client, L"You must be docked in order to use this command.");
			return;
		}
		auto baseVal = base.value();
		if (std::ranges::find(global->config.restrictedBasesHashed, baseVal) != global->config.restrictedBasesHashed.end())
		{
			PrintUserCmdText(client, L"Error: The base you're attempting to use depot on is restricted.");
			return;
		}

		if (cmd == L"store")
		{
			UserCmdStoreItem(client, param, base.value());
		}
		else if (cmd == L"list")
		{
			UserCmdGetItems(client, param, base.value());
		}
		else if (cmd == L"withdraw")
		{
			UserCmdWithdrawItem(client, param, base.value());
		}
		else if (cmd == L"liststored")
		{
			UserCmdGetDepotItems(client, param, base.value());
		}
		else
		{
			PrintUserCmdText(client, L"Invalid Command. Refer to /depot to see usage.");
		}
	}

	const std::vector commands = {{
	    CreateUserCommand(L"/depot", L"<store/list/withdraw/liststored>", UserCmdDepot,
	        L"Stores cargo and equipment at the base you are docked at, or withdraws it. Enter /depot to see what each option does."),
	}};

} // namespace Plugins::Depot

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::Depot;

REFL_AUTO(type(Config), field(restrictedBases), field(restrictedItems), field(costPerStackWithdraw, AttrMin {0u}, AttrMax {100000u}),
    field(costPerStackStore, AttrMin {0u}, AttrMax {100000u}))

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
	pi->returnCode(&global->returnCode);
	pi->commands(&commands);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
}