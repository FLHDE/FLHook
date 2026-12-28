#include "SolarControl.hpp"

namespace Plugins::SolarControl
{
	/** @brief Called when a player selects a target. */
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

		if (Hk::Math::Distance3D(shipPosition, airlockPosition) > global->config.airlockDockRange)
		{
			PrintUserCmdText(client, L"Dock denied. Destination is too far.");
			return;
		}

		pub::SpaceObj::DockRequest(ship.value(), target.iSpaceId);
	}

	/** @brief Repairs the solars that players can dock at, because docking at them does not work otherwise. */
	void RelativeHealthTimer()
	{
		for (const auto& [spaceId, solar] : global->spawnedSolars)
		{
			if (Universe::get_base(solar.baseId))
				pub::SpaceObj::SetRelativeHealth(spaceId, 1.0f);
		}
	}

	/** @brief Lets players ask again for permission to dock. */
	void ClearDockingRequestsTimer()
	{
		global->pendingDockingRequests.clear();
	}

	/** @brief Called when a player has undocked. */
	void PlayerLaunch([[maybe_unused]] ShipId& shipId, ClientId& client)
	{
		// Only players who docked at a base with a redirect have an entry, see BaseEnter
		const auto redirect = global->pendingRedirects.find(client);
		if (redirect == global->pendingRedirects.end())
		{
			return;
		}

		const uint redirectBase = redirect->second;
		global->pendingRedirects.erase(redirect);
		global->redirected.insert(client); // before Beam, because the player can arrive in there
		if (const auto beamResult = Hk::Player::Beam(client, redirectBase); beamResult.has_error())
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Error when beaming player: {}", ToNarrow(Hk::Err::ErrGetText(beamResult.error()))));
			global->redirected.erase(client);
		}
		else
		{
			PrintUserCmdText(client, L"Redirecting undock. Please launch again.");
		}
	}

	/** @brief Called when a player has docked. */
	void BaseEnter(const uint& baseId, ClientId& client)
	{
		// The next launch is a normal one if the base has no redirect, or if a redirect has just brought the player here
		const auto redirect = global->baseRedirects.find(baseId);
		if (global->redirected.erase(client) || redirect == global->baseRedirects.end())
			global->pendingRedirects.erase(client);
		else
			global->pendingRedirects[client] = redirect->second;
	}

	/** @brief Forgets a player who leaves. */
	void ClearClientInfo(ClientId& client)
	{
		global->pendingRedirects.erase(client);
		global->redirected.erase(client);
	}
} // namespace Plugins::SolarControl
