#include "Hangar.h"

namespace Plugins::Hangar
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings, and creates the table for the ships if there is none yet. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->blockedBases = CreateIDs(global->config.blockedBases);
		CreateSqlTable();
	}

	/**
	 * @brief Finds the name of a ship.
	 * @param archetype The type of the ship.
	 * @return The name.
	 */
	static std::wstring GetShipName(uint archetype)
	{
		const auto* ship = Archetype::GetShip(archetype);
		return ship ? Hk::Message::GetWStringFromIdS(ship->iIdsName) : L"unknown ship";
	}

	/**
	 * @brief Finds the base that the player is docked at. If they can't use a hangar there, tells them why.
	 * @param client The player.
	 * @return The base, or 0.
	 */
	static uint GetHangarBase(ClientId client)
	{
		if (SqlHelpers::IsTemporary(global->sql))
		{
			PrintUserCmdText(client, L"The hangar is not available.");
			return 0;
		}

		const auto base = Hk::Player::GetCurrentBase(client);
		if (base.has_error())
		{
			PrintUserCmdText(client, L"You have to be docked at a base.");
			return 0;
		}

		if (std::ranges::find(global->blockedBases, base.value()) != global->blockedBases.end())
		{
			PrintUserCmdText(client, L"There is no hangar at this base.");
			return 0;
		}

		return base.value();
	}

	/**
	 * @brief Finds the ship that players get when they store their own.
	 * @return The ship, or nothing if the settings have a mistake.
	 */
	static std::optional<Ship> GetReplacement()
	{
		Ship ship;
		ship.archetype = CreateID(global->config.replacementShip.c_str());
		uint loadout = 0;
		if (Archetype::GetShip(ship.archetype) && pub::GetLoadoutID(loadout, global->config.replacementLoadout.c_str()) == 0 &&
		    pub::GetLoadout(ship.equipment, loadout) == 0)
			return ship;

		Console::ConErr(std::format("hangar: There is no ship {} with the loadout {}, so players can't store their ships",
		    global->config.replacementShip,
		    global->config.replacementLoadout));
		return std::nullopt;
	}

	/**
	 * @brief Checks whether the player only has the ship that they got when they stored their own. They can have used up or sold something of it.
	 * @param client The player.
	 * @param replacement The ship that players get.
	 * @return True if that is the case.
	 */
	static bool HasReplacement(ClientId client, const Ship& replacement)
	{
		if (Players[client].shipArchetype != replacement.archetype)
			return false;

		std::map<uint, int> remaining;
		for (const auto& item : replacement.equipment.equip)
			remaining[item.iArchId] += static_cast<int>(item.iCount);
		for (const auto& item : Players[client].equipDescList.equip)
		{
			if ((remaining[item.iArchId] -= static_cast<int>(item.iCount)) < 0)
				return false;
		}
		return true;
	}

	/**
	 * @brief Finds the ship of the player, if it can be stored. Tells the player if not.
	 * @param client The player.
	 * @param base The base.
	 * @return The ship, or nothing if it can't be stored.
	 */
	static std::optional<Ship> GetShipToStore(ClientId client, uint base)
	{
		const auto& data = Players[client];
		const auto& equipment = data.equipDescList.equip;
		if (std::any_of(equipment.begin(), equipment.end(), [](const EquipDesc& item) { return item.bMission; }))
		{
			PrintUserCmdText(client, L"You can't store a ship with things for a mission on board.");
			return std::nullopt;
		}

		const auto& parts = data.collisionGroupDesc.data;
		if (data.fRelativeHealth < 1.f || std::any_of(parts.begin(), parts.end(), [](const CollisionGroupDesc& part) { return part.health < 1.f; }))
		{
			PrintUserCmdText(client, L"Your ship is damaged. Repair it first.");
			return std::nullopt;
		}

		if (!Hk::Player::CanPay(client, global->config.cost))
			return std::nullopt;

		return Ship {0, base, data.shipArchetype, EquipDescVector(data.equipDescList), data.weaponGroup.value.c_str()};
	}

	/**
	 * @brief Gives the player another ship. The one that they have is stored, unless it is only the replacement for one. Tells the player if this is not
	 * possible.
	 * @param client The player.
	 * @param base The base.
	 * @param newShip The other ship.
	 * @param isFromHangar Whether the other ship is one of those that the player has stored.
	 * @return False if it is not possible.
	 */
	static bool ChangeShip(ClientId client, uint base, const Ship& newShip, bool isFromHangar)
	{
		if (ClientInfo[client].iTradePartner)
		{
			PrintUserCmdText(client, L"You can't change your ship while trading.");
			return false;
		}

		// If the server doesn't save the player afterwards, there could be two of a ship.
		if (Hk::Player::AntiCheat(client).has_error())
			return false;

		const auto replacement = GetReplacement();
		std::optional<Ship> stored;
		if (!isFromHangar || !replacement || !HasReplacement(client, *replacement))
		{
			stored = GetShipToStore(client, base);
			if (!stored)
				return false;
		}

		ChangeShips(client, stored ? &*stored : nullptr, isFromHangar ? &newShip : nullptr);
		if (stored)
			Hk::Player::RemoveCash(client, global->config.cost);
		Hk::Player::SetShip(client, newShip.archetype, newShip.equipment, newShip.weaponGroups);
		Hk::Player::SaveChar(client);

		if (stored)
			PrintUserCmdText(client, std::format(L"Your {} is in the hangar.", GetShipName(stored->archetype)));
		return true;
	}

	/** @brief What the command can list. */
	enum class Where
	{
		All,
	};

	/**
	 * @brief Lists the ships of a player at all bases.
	 * @param client The player.
	 */
	static void ShowAllShips(ClientId client)
	{
		const auto ships = GetShips(client);
		if (ships.empty())
			PrintUserCmdText(client, L"You have no ships in the hangars.");

		for (const auto& ship : ships)
		{
			const auto* base = Universe::get_base(ship.base);
			PrintUserCmdText(
			    client, std::format(L"{}: {}", base ? Hk::Message::GetWStringFromIdS(base->baseIdS) : L"unknown base", GetShipName(ship.archetype)));
		}
	}

	/**
	 * @brief Finds the ships of a player at a base. Their order gives them the numbers that /hangar shows and expects.
	 * @param client The player.
	 * @param base The base.
	 * @return The ships.
	 */
	static std::vector<Ship> GetShipsAt(ClientId client, uint base)
	{
		auto ships = GetShips(client);
		std::erase_if(ships, [base](const Ship& ship) { return ship.base != base; });
		return ships;
	}

	/**
	 * @brief The command /hangar: lists the ships of the player.
	 * @param client The player.
	 * @param where Whether the player wants to see all bases, and not only this one.
	 */
	void UserCmdShowShips(ClientId client, std::optional<Where> where)
	{
		if (where)
		{
			ShowAllShips(client);
			return;
		}

		const uint base = GetHangarBase(client);
		if (!base)
			return;

		const auto ships = GetShipsAt(client, base);
		if (ships.empty())
		{
			PrintUserCmdText(client, L"You have no ships in this hangar. Type /hangar store to leave yours here, or /hangar all to see the other bases.");
			return;
		}

		uint number = 1;
		for (const auto& ship : ships)
			PrintUserCmdText(client, std::format(L"{} = {}", number++, GetShipName(ship.archetype)));
		PrintUserCmdText(client, L"Type /hangar take and a number to get a ship. Yours stays here then.");
	}

	/**
	 * @brief The command /hangar store: leaves the ship at the base, and gives the player a simple one.
	 * @param client The player.
	 */
	void UserCmdStoreShip(ClientId client)
	{
		const uint base = GetHangarBase(client);
		if (!base)
			return;

		const auto replacement = GetReplacement();
		if (!replacement)
		{
			PrintUserCmdText(client, L"The hangar is not available.");
			return;
		}

		const auto replacementName = GetShipName(replacement->archetype);
		if (HasReplacement(client, *replacement))
		{
			PrintUserCmdText(client, std::format(L"You can't store this {}, because you would only get the same one instead.", replacementName));
			return;
		}

		if (const uint maximum = global->config.maximumShips; GetShips(client).size() >= maximum)
		{
			PrintUserCmdText(client, std::format(L"The hangars only have room for {} of your ships. Type /hangar all to see where they are.", maximum));
			return;
		}

		if (ChangeShip(client, base, *replacement, false))
			PrintUserCmdText(client, std::format(L"You have a {} until you get another ship, here or from a dealer.", replacementName));
	}

	/**
	 * @brief The command /hangar take: gets a ship back, and leaves the one that the player has.
	 * @param client The player.
	 * @param number The number of the ship in the list.
	 */
	void UserCmdTakeShip(ClientId client, uint number)
	{
		const uint base = GetHangarBase(client);
		if (!base)
			return;

		const auto ships = GetShipsAt(client, base);
		if (number == 0 || number > ships.size())
		{
			PrintUserCmdText(client, std::format(L"There is no number {} in the list. Type /hangar to see it.", number));
			return;
		}

		const auto& ship = ships[number - 1];
		if (!Archetype::GetShip(ship.archetype))
		{
			PrintUserCmdText(client, L"This ship no longer exists on this server.");
			return;
		}

		if (ChangeShip(client, base, ship, true))
			PrintUserCmdText(client, std::format(L"You have your {} back.", GetShipName(ship.archetype)));
	}

	const std::vector commands = {
	    PlayerCommand(L"/hangar", L"[all]", UserCmdShowShips, L"Lists the ships that you have left at this base, or at all bases."),
	    PlayerCommand(L"/hangar store", L"", UserCmdStoreShip,
	        L"Leaves your ship at this base, with its equipment and cargo. You get a simple one until you have another."),
	    PlayerCommand(L"/hangar take", L"<number>", UserCmdTakeShip,
	        L"Gets a ship back, and leaves the one that you have here. The number is the one that /hangar shows."),
	};
} // namespace Plugins::Hangar

using namespace Plugins::Hangar;

REFL_AUTO(type(Config),
    field(owner,
        AttrHelp("Whether all characters of an account share their ships, or only the character who has stored a ship can take it. Ships are not lost if you "
                 "change this.")),
    field(maximumShips, AttrMin {1u}, AttrHelp("How many ships a player can have in the hangars of all bases together.")),
    field(
        cost, AttrHelp("What it costs to store a ship, in credits. This should not be less than the ship below is worth, because players can sell that one.")),
    field(blockedBases, AttrPick(GameList::Bases), AttrHelp("There is no hangar at these bases.")),
    field(replacementShip, AttrPick(GameList::Ships),
        AttrHelp("Nobody can be without a ship, so players get this one when they store theirs. They lose it when they take a ship from the hangar.")),
    field(replacementLoadout, AttrPick(GameList::Loadouts), AttrHelp("The equipment of that ship.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Hangar");
	pi->shortName("hangar");
	pi->description("Players can leave a ship with its equipment and cargo at a base, and come back for it later.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__MoveCharacter, &MoveCharacter, HookStep::After);
}
