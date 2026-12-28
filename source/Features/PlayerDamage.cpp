#include "Features/PlayerDamage.hpp"

/**
 * @brief Checks whether a player cannot be damaged yet because they have just launched. They cannot damage others in that time either.
 * @param client The player.
 * @return True if that is the case.
 */
static bool IsSpawnProtected(ClientId client)
{
	auto& info = ClientInfo[client];
	if (info.isSpawnProtected && (Hk::Time::GetUnixMiliseconds() - info.spawnTime) > FLHookConfig::GetConst()->general.antiDockKill)
		info.isSpawnProtected = false;
	return info.isSpawnProtected;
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
	const auto& systems = FLHookConfig::GetConst()->general.noPVPSystemsHashed;
	return std::ranges::find(systems, systemId) != systems.end();
}

/** @brief Checks whether one player may damage another one now. */
bool AllowPlayerDamage(ClientId client, ClientId clientTarget)
{
	auto [result, skip] = CallPluginsBefore<bool>(HookedCall::IEngine__AllowPlayerDamage, client, clientTarget);
	if (skip)
		return result;

	return !clientTarget || !(IsSpawnProtected(clientTarget) || IsSpawnProtected(client) || IsInNoPVPSystem(client));
}
