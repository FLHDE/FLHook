/**
 * @date Feb 2010
 * @author Cannon (Ported by Raikkonen 2022)
 * @defgroup CargoDrop Cargo Drop
 * @brief
 * The "Cargo Drop" plugin handles consequences for a player who disconnects whilst in space and allows servers to ensure that cargo items are dropped on player
 * death rather than lost. Is also allows server owners to set additional commodities that are spawned as loot when a player ship dies based on hull mass (i.e.
 * salvage).
 *
 * @paragraph cmds Player Commands
 * There are no player commands in this plugin.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *   "cargoDropContainer": "lootcrate_ast_loot_metal",
 *   "disconnectMsg": "%player is attempting to engage cloaking device",
 *   "disconnectingPlayersRange": 5000.0,
 *   "playerOnDeathCargo": ["commodity_super_alloys", "commodity_engine_components"]
 *   "hullDropFactor": 0.1,
 *   "killDisconnectingPlayers": true,
 *   "lootDisconnectingPlayers": true,
 *   "noLootItems": [],
 *   "reportDisconnectingPlayers": true
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * None.
 */

// Includes
#include "CargoDrop.h"

namespace Plugins::CargoDrop
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->playerOnDeathCargo.clear();
		global->noLootItemsIds.clear();
		for (const auto& cargo : config.playerOnDeathCargo)
		{
			global->playerOnDeathCargo.push_back(CreateID(cargo.c_str()));
		}

		for (const auto& noLootItem : config.noLootItems)
		{
			global->noLootItemsIds.push_back(CreateID(noLootItem.c_str()));
		}

		global->cargoDropContainerId = CreateID(config.cargoDropContainer.c_str());
		global->config = std::make_unique<Config>(config);
	}

	/** @ingroup CargoDrop
	 * @brief Return true if an item may be dropped into space.
	 */
	static bool CanBeDropped(const CARGO_INFO& item)
	{
		return !item.bMounted && std::ranges::find(global->noLootItemsIds, item.iArchId) == global->noLootItemsIds.end();
	}

	/** @ingroup CargoDrop
	 * @brief Return the position next to a ship where its cargo is dropped.
	 */
	static Vector GetDropPosition(ShipId ship)
	{
		auto [position, _] = Hk::Solar::GetLocation(ship, IdType::Ship).value();
		position.x += 30.0f;
		return position;
	}

	/** @ingroup CargoDrop
	 * @brief Drain the shields of a ship and stop it. This has to be repeated until the player is gone.
	 */
	static void StopShip(ClientId client, ShipId ship, Info& info)
	{
		pub::SpaceObj::DrainShields(ship);

		// Simulate an update that the client would send if the ship did not move
		info.lastTimestamp += 1.0;
		SSPObjUpdateInfo updateInfo {};
		updateInfo.dTimestamp = info.lastTimestamp;
		updateInfo.vPos = info.lastPosition;
		updateInfo.vDir = info.lastDirection;
		Server.SPObjUpdate(updateInfo, client);
	}

	/** @ingroup CargoDrop
	 * @brief Tell all players in range that a player disconnects.
	 */
	static void ReportDisconnect(ClientId client, const std::wstring& characterName)
	{
		auto message = ReplaceStr(stows(global->config->disconnectMsg), L"%time", GetTimeString(FLHookConfig::i()->general.localTime));
		message = ReplaceStr(message, L"%player", characterName);
		PrintLocalUserCmdText(client, message, global->config->disconnectingPlayersRange);
	}

	/** @ingroup CargoDrop
	 * @brief Drop everything that is not mounted into space.
	 */
	static void DropCargo(ClientId client, ShipId ship, const std::wstring& characterName)
	{
		const auto system = Hk::Player::GetSystem(client);
		int remainingHoldSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, remainingHoldSize);
		if (system.has_error() || cargo.has_error())
			return;

		const auto position = GetDropPosition(ship);
		for (const auto& item : cargo.value())
		{
			if (!CanBeDropped(item))
				continue;

			Hk::Player::RemoveCargo(characterName, static_cast<ushort>(item.iId), item.iCount);
			Server.MineAsteroid(system.value(), position, global->cargoDropContainerId, item.iArchId, item.iCount, client);
		}
		Hk::Player::SaveChar(characterName);
	}

	/** @ingroup CargoDrop
	 * @brief Timer that checks if a player has disconnected and punishes them if so.
	 */
	void DisconnectCheck()
	{
		const auto& config = *global->config;
		for (auto& [client, info] : global->info)
		{
			if (!Hk::Client::IsValidClientID(client) || Hk::Client::IsInCharSelectMenu(client))
				continue;

			const auto ship = Hk::Player::GetShip(client);
			if (ship.has_error() || (!ClientInfo[client].tmF1Time && !ClientInfo[client].tmF1TimeDisconnect))
				continue;

			StopShip(client, ship.value(), info);

			if (info.f1DisconnectProcessed)
				continue;
			info.f1DisconnectProcessed = true;

			const std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
			if (config.reportDisconnectingPlayers)
				ReportDisconnect(client, characterName);

			// The rest only happens if somebody is there to profit from it
			if (config.lootDisconnectingPlayers && Hk::Player::IsInRange(client, config.disconnectingPlayersRange))
				DropCargo(client, ship.value(), characterName);
			if (config.killDisconnectingPlayers && Hk::Player::IsInRange(client, config.disconnectingPlayersRange))
				pub::SpaceObj::SetRelativeHealth(ship.value(), 0.0f);
		}
	}

	const std::vector<Timer> timers = {{DisconnectCheck, 1}};

	/** @ingroup CargoDrop
	 * @brief Hook for ship destruction. It's easier to hook this than the PlayerDeath one. Drop a percentage of cargo + some loot representing ship bits.
	 */
	void SendDeathMsg([[maybe_unused]] const std::wstring& message, const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		const auto& config = *global->config;
		if (config.hullDropFactor == 0.0f || !config.enablePlayerCargoDropOnDeath)
			return;

		int remainingHoldSize = 0;
		const auto cargo = Hk::Player::EnumCargo(clientVictim, remainingHoldSize);
		const auto ship = Hk::Player::GetShip(clientVictim);
		const auto shipId = Hk::Player::GetShipID(clientVictim);
		if (cargo.has_error() || ship.has_error() || shipId.has_error())
			return;

		const auto position = GetDropPosition(ship.value());
		for (const auto& item : cargo.value())
		{
			if (CanBeDropped(item) && !item.bMission)
				Server.MineAsteroid(
				    system, position, global->cargoDropContainerId, item.iArchId, std::min(item.iCount, config.maxPlayerCargoDropCount), clientKiller);
		}

		const auto* shipArchetype = Archetype::GetShip(shipId.value());
		if (const auto hullDropTotal = static_cast<int>(config.hullDropFactor * shipArchetype->fMass); hullDropTotal > 0)
		{
			Console::ConDebug(std::format("Cargo drop in system {:#X} at {:.2f}, {:.2f}, {:.2f} for ship size of shipMass={} iHullDrop={}\n",
			    system,
			    position.x,
			    position.y,
			    position.z,
			    shipArchetype->fMass,
			    hullDropTotal));

			for (const auto& playerCargo : global->playerOnDeathCargo)
				Server.MineAsteroid(system, position, global->cargoDropContainerId, playerCargo, hullDropTotal, clientKiller);
		}
	}

	/** @ingroup CargoDrop
	 * @brief Clear our variables so that we can recycle clients without confusion.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->info.erase(client);
	}

	/** @ingroup CargoDrop
	 * @brief Hook on SPObjUpdate, used to get the timestamp from the player. Used to figure out if the player has disconnected in the timer.
	 */
	void SPObjUpdate(struct SSPObjUpdateInfo const& ui, ClientId& client)
	{
		global->info[client].lastTimestamp = ui.dTimestamp;
		global->info[client].lastPosition = ui.vPos;
		global->info[client].lastDirection = ui.vDir;
	}
} // namespace Plugins::CargoDrop

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::CargoDrop;
REFL_AUTO(type(Config), field(reportDisconnectingPlayers, AttrHelp("Tells everyone nearby when a player disconnects in space.")),
    field(killDisconnectingPlayers, AttrHelp("Kills players who disconnect in space while another player is nearby.")),
    field(lootDisconnectingPlayers, AttrHelp("Drops the cargo of players who disconnect in space while another player is nearby.")),
    field(disconnectingPlayersRange, AttrHelp("What counts as nearby for the settings above, in metres.")),
    field(hullDropFactor, AttrHelp("How many ship parts a destroyed ship leaves behind: its mass multiplied by this. With 0 it leaves none.")),
    field(disconnectMsg, AttrHelp("What players nearby are told when someone disconnects. %player is replaced with the name.")),
    field(cargoDropContainer, AttrPick(GameList::Equipment), AttrHelp("The container that floats in space with the dropped cargo.")),
    field(playerOnDeathCargo, AttrPick(GameList::Goods), AttrHelp("The ship parts that a destroyed ship leaves behind.")),
    field(noLootItems, AttrPick(GameList::Goods), AttrHelp("These items are never dropped.")),
    field(enablePlayerCargoDropOnDeath, AttrHelp("Makes players drop their cargo and all equipment that isn't mounted when they die.")),
    field(maxPlayerCargoDropCount, AttrHelp("The most that is dropped of each kind of cargo.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Cargo Drop");
	pi->shortName("cargo_drop");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMsg);
	pi->emplaceHook(HookedCall::IServerImpl__SPObjUpdate, &SPObjUpdate);
}
