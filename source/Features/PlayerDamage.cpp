#include "Features/PlayerDamage.hpp"

/**
 * @brief Checks whether a player cannot be damaged yet because they have just launched. They cannot damage others in that time either.
 * @param client The player.
 * @return True if that is the case.
 */
static bool IsSpawnProtected(ClientId client)
{
	auto& info = ClientInfo[client];
	if (info.bSpawnProtected && (Hk::Time::GetUnixMiliseconds() - info.tmSpawnTime) > FLHookConfig::c()->general.antiDockKill)
		info.bSpawnProtected = false;
	return info.bSpawnProtected;
}

/**
 * @brief Checks whether a player is in a system where players can't damage each other.
 * @param client The player.
 * @return True if that is the case.
 */
static bool IsInNoPVPSystem(ClientId client)
{
	uint systemId = 0;
	pub::Player::GetSystem(client, systemId);
	const auto& systems = FLHookConfig::c()->general.noPVPSystemsHashed;
	return std::ranges::find(systems, systemId) != systems.end();
}

bool AllowPlayerDamage(ClientId client, ClientId clientTarget)
{
	auto [rval, skip] = CallPluginsBefore<bool>(HookedCall::IEngine__AllowPlayerDamage, client, clientTarget);
	if (skip)
		return rval;

	return !clientTarget || !(IsSpawnProtected(clientTarget) || IsSpawnProtected(client) || IsInNoPVPSystem(client));
}
