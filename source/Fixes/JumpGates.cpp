#include "Fixes/Fixes.hpp"

namespace Fixes
{
	/** @brief Called when a ship may dock. */
	void EndCruiseAtGate(uint shipId, uint target)
	{
		TRY_HOOK
		{
			if (!FLHookConfig::GetConst()->fixes.endCruiseAtGates)
				return;
			uint type = 0;
			pub::SpaceObj::GetType(target, type);
			const auto client = Hk::Client::GetClientIdByShip(shipId);
			if (!(type & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE)) || client.has_error())
				return;

			XActivateCruise cruise {shipId, false};
			ClientInfo[client.value()].isCruiseActive = false;
			Server.ActivateCruise(client.value(), cruise);
			GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATECRUISE(client.value(), cruise);
		}
		CATCH_HOOK({})
	}

	/** @brief Stops a ship that has come out of a jump gate or jump hole. */
	void StopAfterJump(uint shipId)
	{
		TRY_HOOK
		{
			auto* ship = FLHookConfig::GetConst()->fixes.endCruiseAtGates ? FindShip(shipId) : nullptr;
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
		CATCH_HOOK({})
	}
} // namespace Fixes
