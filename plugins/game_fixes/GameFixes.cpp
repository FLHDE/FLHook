// Fixes mistakes of the game that are no crashes. They were found by Freelancer: Sirius Revival, and the fixes come from their server plugin.

#include "GameFixes.hpp"

namespace Plugins::GameFixes
{
	const auto global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Shields and engines
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Tells a player about the shield of something that has just come into view, because the game forgets to do that.
	 * @param client The player.
	 * @param spaceId The ship or solar.
	 */
	static void SendShield(ClientId client, uint spaceId)
	{
		auto* object = FindObject(spaceId);
		const auto* shield = object ? GetEquipment(*object).FindFirst(CEquip::Shield) : nullptr;
		if (!shield)
			return;

		if (!shield->IsActive())
		{
			XActivateEquip equip {spaceId, shield->GetID(), false};
			GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATEEQUIP(client, equip);
		}

		// If the shield does not recharge, the player would see a full one forever
		if (shield->GetHitPoints() != shield->GetMaxHitPoints())
		{
			DamageList damage;
			damage.add_damage_entry(shield->GetID(), shield->GetHitPoints(), static_cast<DamageEntry::SubObjFate>(0));
			GetClientInterface()->Send_FLPACKET_SERVER_DAMAGEOBJECT(client, spaceId, damage);
		}
	}

	/**
	 * @brief Called after a player gets to know about a solar.
	 * @param client The player.
	 * @param solar The solar.
	 */
	void AfterCreateSolar(ClientId& client, FLPACKET_CREATESOLAR& solar)
	{
		if (global->config.syncShields)
			SendShield(client, solar.iSpaceId);
	}

	/**
	 * @brief Called after a player gets to know about a ship.
	 * @param client The player.
	 * @param packet The ship.
	 */
	void AfterCreateShip(ClientId& client, FLPACKET_CREATESHIP& packet)
	{
		if (global->config.syncShields)
			SendShield(client, packet.iSpaceId);

		if (!global->config.syncEngines)
			return;
		if (const auto* ship = FindShip(packet.iSpaceId); ship && ship->is_cruise_active())
		{
			XActivateCruise cruise {packet.iSpaceId, true};
			GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATECRUISE(client, cruise);
		}
	}

	/**
	 * @brief Called when a player switches a piece of equipment on or off. An engine that is off must not use power.
	 * @param client The player.
	 * @param equip The piece of equipment.
	 */
	void ActivateEquip([[maybe_unused]] ClientId& client, const XActivateEquip& equip)
	{
		if (!global->config.syncEngines || equip.bActivate)
			return;
		auto* ship = FindShip(equip.iSpaceId);
		if (!ship)
			return;
		if (const auto* equipment = GetEquipment(*ship).FindByID(equip.sId); equipment && equipment->GetType() == CEquip::Engine)
			ship->set_throttle(0);
	}

	/**
	 * @brief Called when a player starts or ends cruise. An engine that was off goes on again then, but the game does not tell the server.
	 * @param client The player.
	 * @param cruise Whether cruise is on.
	 */
	void ActivateCruise(ClientId& client, const XActivateCruise& cruise)
	{
		if (!global->config.syncEngines || !cruise.bActivate)
			return;
		auto* ship = FindShip(cruise.ship);
		if (!ship)
			return;
		if (const auto* engine = GetEquipment(*ship).FindFirst(CEquip::Engine); engine && !engine->IsActive())
		{
			ClientInfo[client].isEngineKilled = false;
			Server.ActivateEquip(client, {cruise.ship, engine->GetID(), true});
		}
	}

	/**
	 * @brief Called when a player tells the server where the ship is and how fast it wants to fly. The server ignores the latter.
	 * @param update The position and the throttle.
	 * @param client The player.
	 */
	void SPObjUpdate(const SSPObjUpdateInfo& update, [[maybe_unused]] ClientId& client)
	{
		auto* ship = global->config.syncEngines ? FindShip(update.ship) : nullptr;
		if (!ship || ship->get_throttle() == update.fThrottle)
			return;

		auto* engine = GetEquipment(*ship).FindFirst(CEquip::Engine);
		const bool wasOff = engine && !engine->IsActive();
		ship->set_throttle(update.fThrottle); // this also switches the engine on
		if (wasOff && update.fThrottle == 0)
			engine->Activate(false);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Jump gates
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Called after a ship got an answer when it wanted to dock. Ends cruise if it flies into a jump gate or jump hole.
	 * @param shipId The ship.
	 * @param target Where it docks.
	 * @param dockPort Which of the docking points.
	 * @param response The answer.
	 */
	void AfterDockCall(const uint& shipId, const uint& target, [[maybe_unused]] const int& dockPort, const DOCK_HOST_RESPONSE& response)
	{
		if (!global->config.endCruiseAtGates || response != PROCEED_DOCK)
			return;
		uint type = 0;
		pub::SpaceObj::GetType(target, type);
		if (!(type & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE)))
			return;

		if (const auto client = Hk::Client::GetClientIdByShip(shipId); client.has_value())
		{
			XActivateCruise cruise {shipId, false};
			ClientInfo[client.value()].isCruiseActive = false;
			Server.ActivateCruise(client.value(), cruise);
			GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATECRUISE(client.value(), cruise);
		}
	}

	/**
	 * @brief Called after a ship has come out of a jump gate or jump hole. Stops it, because the game would let it fly on with the throttle from before.
	 * @param system The system.
	 * @param shipId The ship.
	 */
	void AfterJumpInComplete([[maybe_unused]] uint& system, uint& shipId)
	{
		auto* ship = global->config.endCruiseAtGates ? FindShip(shipId) : nullptr;
		const auto client = Hk::Client::GetClientIdByShip(shipId);
		const auto location = Hk::Solar::GetLocation(shipId, IdType::Ship);
		if (!ship || client.has_error() || location.has_error())
			return;

		ship->set_throttle(0);

		SSPObjUpdateInfo update {};
		update.ship = shipId;
		update.vPos = location.value().first;
		update.vDir = Hk::Math::MatrixToQuaternion(location.value().second);
		update.cState = 0x13; // nobody knows what it means
		Server.SPObjUpdate(update, client.value());
		GetClientInterface()->Send_FLPACKET_COMMON_UPDATEOBJECT(client.value(), update);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Missions
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Ends the mission of a player, if there is one.
	 * @param client The player.
	 */
	static void AbortMission(ClientId client)
	{
		uint mission = 0;
		pub::Player::GetMsnID(client, mission);
		if (!mission)
			return;
		Server.AbortMission(client, mission);
		pub::Player::SetMsnID(client, 0, 0, false, 0); // the server only does this for missions that it knows
	}

	/**
	 * @brief Called when a player selects a character. Someone who takes the same one again may go on with the mission.
	 * @param characterFile The file of the character.
	 * @param client The player.
	 */
	void CharacterSelect(const std::string& characterFile, ClientId& client)
	{
		std::string& lastCharacter = global->characters[client];
		if (global->config.abortMissions && lastCharacter != characterFile)
			AbortMission(client);
		lastCharacter = characterFile;
	}

	/**
	 * @brief Called when a player leaves the server.
	 * @param client The player.
	 * @param connection How the connection has ended.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const EFLConnection& connection)
	{
		if (global->config.abortMissions)
			AbortMission(client);
		global->characters.erase(client);
		global->boughtShips.erase(client);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Nanobots and shield batteries
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Called when a player buys something. Remembers which ship it is.
	 * @param purchase What they buy.
	 * @param client The player.
	 */
	void GFGoodBuy(const SGFGoodBuyInfo& purchase, ClientId& client)
	{
		global->boughtShips.erase(client);
		const GoodInfo* package = GoodList::find_by_id(purchase.iGoodId);
		if (!package || package->iType != GOODINFO_TYPE_SHIP)
			return;
		if (const GoodInfo* hull = GoodList::find_by_id(package->iHullGoodId); hull && hull->iType == GOODINFO_TYPE_HULL)
			global->boughtShips[client] = hull->shipGoodId;
	}

	/**
	 * @brief Finds how many nanobots or shield batteries a ship can have.
	 * @param ship The ship.
	 * @param item The nanobots or the batteries.
	 * @return The number, or nothing if the item is something else.
	 */
	static std::optional<int> GetLimit(const Archetype::Ship& ship, const EquipDesc& item)
	{
		const auto* equipment = Archetype::GetEquipment(item.iArchId);
		if (!equipment)
			return std::nullopt;
		if (equipment->get_class_type() == Archetype::REPAIR_KIT)
			return ship.iMaxNanobots;
		if (equipment->get_class_type() == Archetype::SHIELD_BATTERY)
			return ship.iMaxShieldBats;
		return std::nullopt;
	}

	/**
	 * @brief Called when the equipment of a player changes. After buying a ship, this is what they had before and what belongs to the ship.
	 * @param equipment The equipment. What does not fit into the new ship is taken out of the list.
	 * @param client The player.
	 */
	void ReqEquipment(const EquipDescList& equipment, ClientId& client)
	{
		const auto boughtShip = global->boughtShips.extract(client);
		const auto* ship = boughtShip.empty() || !global->config.limitNanobots ? nullptr : Archetype::GetShip(boughtShip.mapped());
		if (!ship)
			return;

		float refund = 0;
		auto& items = const_cast<EquipDescList&>(equipment).equip; // the server reads it after this
		for (auto item = items.begin(); item != items.end();)
		{
			const auto limit = GetLimit(*ship, *item);
			const int excess = limit ? item->iCount - *limit : 0;
			if (excess <= 0)
			{
				++item;
				continue;
			}

			if (const auto* good = GoodList::find_by_archetype(item->iArchId))
				refund += good->fPrice * static_cast<float>(excess);
			item->iCount = *limit;
			if (*limit)
				++item;
			else
				item = items.erase(item);
		}

		if (refund > 0)
			Hk::Player::AddCash(client, static_cast<uint>(std::ceil(refund)));
	}
} // namespace Plugins::GameFixes

using namespace Plugins::GameFixes;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	using enum HookedCall;
	using enum HookStep;
	info->SetName("Game Fixes");
	info->SetShortName("game_fixes");
	info->SetDescription("Fixes small mistakes of the game: how shields and engines of others look, cruise after a jump, missions that go on without the "
	                     "player, and too many nanobots in a new ship.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IClientImpl__Send_FLPACKET_SERVER_CREATESHIP, &AfterCreateShip, After);
	info->AddHook(IClientImpl__Send_FLPACKET_SERVER_CREATESOLAR, &AfterCreateSolar, After);
	info->AddHook(IServerImpl__ActivateEquip, &ActivateEquip);
	info->AddHook(IServerImpl__ActivateCruise, &ActivateCruise);
	info->AddHook(IServerImpl__SPObjUpdate, &SPObjUpdate);
	info->AddHook(IEngine__DockCall, &AfterDockCall, After);
	info->AddHook(IServerImpl__JumpInComplete, &AfterJumpInComplete, After);
	info->AddHook(IServerImpl__CharacterSelect, &CharacterSelect);
	info->AddHook(IServerImpl__DisConnect, &DisConnect);
	info->AddHook(IServerImpl__GFGoodBuy, &GFGoodBuy);
	info->AddHook(IServerImpl__ReqEquipment, &ReqEquipment);
}
