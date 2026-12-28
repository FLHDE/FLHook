#include "Fixes/Fixes.hpp"

namespace Fixes
{
	/**
	 * @brief Finds a ship if the server has to know about its engine.
	 * @param shipId The ship.
	 * @return The ship, or null if there is none or the setting is off.
	 */
	static CShip* FindShipToSync(uint shipId)
	{
		return FLHookConfig::GetConst()->fixes.syncEngines ? FindShip(shipId) : nullptr;
	}

	/** @brief Tells a player if a ship that has just come into view is in cruise, because the game forgets to do that. */
	void SendCruise(ClientId client, uint shipId)
	{
		TRY_HOOK
		{
			if (const auto* ship = FindShipToSync(shipId); ship && ship->is_cruise_active())
			{
				XActivateCruise cruise {shipId, true};
				GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATECRUISE(client, cruise);
			}
		}
		CATCH_HOOK({})
	}

	/** @brief Lets the server know how fast a ship wants to fly. */
	void SetThrottle(const SSPObjUpdateInfo& update)
	{
		TRY_HOOK
		{
			auto* ship = FindShipToSync(update.ship);
			if (!ship || ship->get_throttle() == update.fThrottle)
				return;

			auto* engine = GetEquipment(*ship).FindFirst(CEquip::Engine);
			const bool wasOff = engine && !engine->IsActive();
			ship->set_throttle(update.fThrottle); // this also switches the engine on
			if (wasOff && update.fThrottle == 0)
				engine->Activate(false);
		}
		CATCH_HOOK({})
	}

	/** @brief Called when the engine of a ship is switched off. */
	void StopEngine(uint shipId)
	{
		TRY_HOOK
		{
			if (auto* ship = FindShipToSync(shipId))
				ship->set_throttle(0);
		}
		CATCH_HOOK({})
	}

	/** @brief Called when a player starts cruise. */
	void StartEngineForCruise(ClientId client, uint shipId)
	{
		TRY_HOOK
		{
			auto* ship = FindShipToSync(shipId);
			const auto* engine = ship ? GetEquipment(*ship).FindFirst(CEquip::Engine) : nullptr;
			if (!engine || engine->IsActive())
				return;

			ClientInfo[client].isEngineKilled = false;
			Server.ActivateEquip(client, {shipId, engine->GetID(), true});
		}
		CATCH_HOOK({})
	}
} // namespace Fixes
