#include "SolarControl.h"

namespace Plugins::SolarControl
{
	/** @ingroup SolarControl
	 * @brief Set target hook. Used to send a docking request if an airlock is selected since vanilla doesn't make this dockable by default. The player has to
	 * be within the configured airlockDockRange of it. From further away they are told why nothing happens
	 */
	void SetTarget(const ClientId& client, struct XSetTarget const& target)
	{
		uint type = 0;
		pub::SpaceObj::GetType(target.iSpaceId, type);

		if (!(type & OBJ_AIRLOCK_GATE) || std::ranges::find(global->pendingDockingRequests, client) != global->pendingDockingRequests.end())
		{
			return;
		}

		const auto ship = Hk::Player::GetShip(client);
		if (ship.has_error())
		{
			return;
		}

		// Listed until the timer clears it, so that neither the request nor the message is repeated if the client sends its target again
		global->pendingDockingRequests.emplace_back(client);

		Vector shipPosition {};
		Vector airlockPosition {};
		Matrix unused {};
		pub::SpaceObj::GetLocation(ship.value(), shipPosition, unused);
		pub::SpaceObj::GetLocation(target.iSpaceId, airlockPosition, unused);

		if (Hk::Math::Distance3D(shipPosition, airlockPosition) > global->config->airlockDockRange)
		{
			PrintUserCmdText(client, L"Dock denied. Destination is too far.");
			return;
		}

		pub::SpaceObj::DockRequest(ship.value(), target.iSpaceId);
	}

	/** @ingroup SolarControl
	 * @brief Timer to set the relative health of spawned solars. This fixes the glitch where spawned solars are not dockable
	 */
	void RelativeHealthTimer()
	{
		for (const auto& [spaceId, solar] : global->spawnedSolars)
		{
			if (Universe::get_base(solar.baseId))
				pub::SpaceObj::SetRelativeHealth(spaceId, 1.0f);
		}
	}

	/** @ingroup SolarControl
	 * @brief Timer to clear the docking requests vector. This vector exists to stop the server from spamming docking requests when using SetTarget
	 */
	void ClearDockingRequestsTimer()
	{
		global->pendingDockingRequests.clear();
	}

	void PlayerLaunch([[maybe_unused]] ShipId& shipId, ClientId& client)
	{
		// Only players who docked at a base with a redirect have an entry, see BaseEnter
		const auto redirect = global->pendingRedirects.find(client);
		if (redirect == global->pendingRedirects.end())
		{
			return;
		}

		const uint redirectBase = redirect->second;
		if (const auto beamResult = Hk::Player::Beam(client, redirectBase); beamResult.has_error())
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Error when beaming player: {}", wstos(Hk::Err::ErrGetText(beamResult.error()))));

			// The player was not moved, so there will be no arrival to clear the entry
			global->pendingRedirects.erase(client);
		}
		else
		{
			PrintUserCmdText(client, L"Redirecting undock. Please launch again.");
		}
	}

	//! Base Enter hook
	void BaseEnter(const uint& baseId, ClientId& client)
	{
		// An entry at this point means the player has just been beamed here by a redirect. Clear it, so that their next launch from this base is a normal one
		if (global->pendingRedirects.erase(client))
		{
			return;
		}

		// Bases without a redirect get no entry. Looking the base up with operator[] would add it to the map with a target of 0, and the launch would then
		// try to beam the player to that
		if (const auto redirect = global->baseRedirects.find(baseId); redirect != global->baseRedirects.end())
		{
			global->pendingRedirects[client] = redirect->second;
		}
	}

	void ClearClientInfo(ClientId& client)
	{
		global->pendingRedirects.erase(client);
	}
} // namespace Plugins::SolarControl
