#include "Features/PlayerDamage.hpp"

/// Players cannot be damaged for a while after they have launched. They cannot damage others in that time either.
static bool IsSpawnProtected(ClientId client)
{
	auto& info = ClientInfo[client];
	if (info.bSpawnProtected && (Hk::Time::GetUnixMiliseconds() - info.tmSpawnTime) > FLHookConfig::c()->general.antiDockKill)
		info.bSpawnProtected = false;
	return info.bSpawnProtected;
}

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
