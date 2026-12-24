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
		const auto toIds = [](const std::vector<std::string>& nicknames) {
			std::vector<uint> ids(nicknames.size());
			std::ranges::transform(nicknames, ids.begin(), [](const std::string& nickname) { return CreateID(nickname.c_str()); });
			return ids;
		};
		global->shipParts = toIds(config.death.shipParts);
		global->neverDropped = toIds(config.neverDropped);
		global->container = CreateID(config.container.c_str());
		global->config = std::make_unique<Config>(config);
	}

	/** @ingroup CargoDrop
	 * @brief Return true if an item may be dropped into space.
	 */
	static bool CanBeDropped(const CARGO_INFO& item)
	{
		return !item.bMounted && std::ranges::find(global->neverDropped, item.iArchId) == global->neverDropped.end();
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
		auto message = ReplaceStr(global->config->disconnecting.message, L"%time", GetTimeString(FLHookConfig::i()->general.localTime));
		message = ReplaceStr(message, L"%player", characterName);
		PrintLocalUserCmdText(client, message, global->config->disconnecting.range);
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
			Server.MineAsteroid(system.value(), position, global->container, item.iArchId, item.iCount, client);
		}
		Hk::Player::SaveChar(characterName);
	}

	/** @ingroup CargoDrop
	 * @brief Timer that checks if a player has disconnected and punishes them if so.
	 */
	void DisconnectCheck()
	{
		const auto& config = global->config->disconnecting;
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
			if (config.report)
				ReportDisconnect(client, characterName);

			// The rest only happens if somebody is there to profit from it
			if (config.dropCargo && Hk::Player::IsInRange(client, config.range))
				DropCargo(client, ship.value(), characterName);
			if (config.kill && Hk::Player::IsInRange(client, config.range))
				pub::SpaceObj::SetRelativeHealth(ship.value(), 0.0f);
		}
	}

	const std::vector<Timer> timers = {{DisconnectCheck, 1}};

	/** @ingroup CargoDrop
	 * @brief Hook for ship destruction. It's easier to hook this than the PlayerDeath one. Drop a percentage of cargo + some loot representing ship bits.
	 */
	void SendDeathMsg([[maybe_unused]] const std::wstring& message, const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		const auto& config = global->config->death;
		if (!config.dropCargo && !config.dropShipParts)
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
			if (config.dropCargo && CanBeDropped(item) && !item.bMission)
				Server.MineAsteroid(system, position, global->container, item.iArchId, std::min(item.iCount, config.maximumCount), clientKiller);
		}

		const auto* shipArchetype = Archetype::GetShip(shipId.value());
		if (const auto hullDropTotal = static_cast<int>(config.partsPerMass * shipArchetype->fMass); config.dropShipParts && hullDropTotal > 0)
		{
			Console::ConDebug(std::format("Cargo drop in system {:#X} at {:.2f}, {:.2f}, {:.2f} for ship size of shipMass={} iHullDrop={}\n",
			    system,
			    position.x,
			    position.y,
			    position.z,
			    shipArchetype->fMass,
			    hullDropTotal));

			for (const auto& playerCargo : global->shipParts)
				Server.MineAsteroid(system, position, global->container, playerCargo, hullDropTotal, clientKiller);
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
REFL_AUTO(type(Disconnecting), field(report, AttrHelp("Tells everyone nearby.")),
    field(message, AttrHelp("What they are told. %player is replaced with the name, and %time with the time.")),
    field(dropCargo, AttrHelp("Drops the cargo of the player if another player is nearby.")),
    field(kill, AttrHelp("Kills the player if another player is nearby.")), field(range, AttrHelp("What counts as nearby, in metres.")));
REFL_AUTO(type(Death), field(dropCargo, AttrHelp("Drops the cargo, and all equipment that isn't mounted.")),
    field(maximumCount, AttrHelp("The most that is dropped of each kind of cargo.")), field(dropShipParts, AttrHelp("Drops parts of the ship.")),
    field(partsPerMass, AttrHelp("How many parts there are for the mass of the ship. With 0.1, a ship with a mass of 100 leaves 10 of each.")),
    field(shipParts, AttrPick(GameList::Goods), AttrHelp("What the parts of a ship are.")));
REFL_AUTO(type(Config), field(disconnecting, AttrHelp("What happens to players who disconnect while they are in space.")),
    field(death, AttrHelp("What the destroyed ship of a player leaves behind.")),
    field(container, AttrPick(GameList::Equipment), AttrHelp("The container that floats in space with the dropped cargo.")),
    field(neverDropped, AttrPick(GameList::Goods), AttrHelp("These items are never dropped, but lost.")));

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
