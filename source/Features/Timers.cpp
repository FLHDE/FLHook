#include "Features/Timers.hpp"

/** @brief Timer: forgets the bans whose time is over. */
void TimerTempBanCheck()
{
	const auto* config = FLHookConfig::GetConst();
	if (config->general.tempBansEnabled)
	{
		TempBanManager::Get()->ClearFinishedTempBans();
	}
}

/**
 * @brief Kicks a player when their time has come, after somebody has decided to kick them.
 * @param client The player.
 * @return False if nobody wants to kick them.
 */
static bool IsBeingKicked(ClientId client)
{
	if (!ClientInfo[client].kickTime)
		return false;

	if (Hk::Time::GetUnixMiliseconds() >= ClientInfo[client].kickTime)
	{
		Hk::Player::Kick(client);
		ClientInfo[client].kickTime = 0;
	}
	return true;
}

/**
 * @brief Kicks a player who does nothing at a base for too long.
 * @param client The player.
 */
static void KickIfIdleInBase(ClientId client)
{
	const uint limit = FLHookConfig::GetConst()->general.antiBaseIdle;
	if (!limit)
		return;

	uint baseId = 0;
	pub::Player::GetBase(client, baseId);
	if (baseId && ClientInfo[client].baseEnterTime && Hk::Time::GetUnixSeconds() >= ClientInfo[client].baseEnterTime + limit)
	{
		AddKickLog(client, "Base idling");
		Hk::Player::MsgAndKick(client, L"Base idling", 10);
		ClientInfo[client].baseEnterTime = 0;
	}
}

/**
 * @brief Kicks a player who does nothing in the character menu for too long.
 * @param client The player.
 */
static void KickIfIdleInCharMenu(ClientId client)
{
	const uint limit = FLHookConfig::GetConst()->general.antiCharMenuIdle;
	if (!limit)
		return;

	uint& enterTime = ClientInfo[client].characterMenuEnterTime;
	if (!Hk::Client::IsInCharSelectMenu(client))
	{
		enterTime = 0;
	}
	else if (!enterTime)
	{
		enterTime = Hk::Time::GetUnixSeconds();
	}
	else if (Hk::Time::GetUnixSeconds() >= enterTime + limit)
	{
		AddKickLog(client, "Charmenu idling");
		Hk::Player::Kick(client);
		enterTime = 0;
	}
}

/** @brief Timer: kicks the players who have to leave. */
void TimerCheckKick()
{
	CallPluginsBefore(HookedCall::FLHook__TimerCheckKick);

	TRY_HOOK
	{
		for (const ClientId client : Hk::Client::GetClients())
		{
			if (IsBeingKicked(client))
				continue;

			KickIfIdleInBase(client);
			KickIfIdleInCharMenu(client);
		}
	}
	CATCH_HOOK({})
}

/** @brief Timer: saves the characters whose cargo has changed a while ago. */
void TimerSaveCharacters()
{
	TRY_HOOK
	{
		for (const ClientId client : Hk::Client::GetClients())
		{
			mstime& saveTime = ClientInfo[client].saveTime;
			if (!saveTime || Hk::Time::GetUnixMiliseconds() < saveTime)
				continue;

			saveTime = 0;
			if (!Hk::Client::IsInCharSelectMenu(client))
				Hk::Player::SaveChar(client);
		}
	}
	CATCH_HOOK({})
}

/** @brief Timer: finishes what waits for a while when a player goes to the character menu or disconnects, and stops the NPCs if the server is too slow. */
void TimerNPCAndF1Check()
{
	CallPluginsBefore(HookedCall::FLHook__TimerNPCAndF1Check);

	TRY_HOOK
	{
		for (const ClientId client : Hk::Client::GetClients())
		{
			if (ClientInfo[client].f1Time && (Hk::Time::GetUnixMiliseconds() >= ClientInfo[client].f1Time))
			{ // they have pressed F1 in space, and the wait is over
				Server.CharacterInfoReq(client, false);
				ClientInfo[client].f1Time = 0;
				ClientInfo[client].ship = 0;
			}
			else if (ClientInfo[client].f1DisconnectTime && (Hk::Time::GetUnixMiliseconds() >= ClientInfo[client].f1DisconnectTime))
			{
				std::array<ulong, 64> data {};
				data[26] = client;
				CallMember<void>(RC_ADDR(0x93E0), data.data());

				ClientInfo[client].f1DisconnectTime = 0;
				continue;
			}
		}

		const auto* config = FLHookConfig::GetConst();
		if (config->general.disableNPCSpawns && (CoreGlobals::GetConst()->serverLoadInMs >= config->general.disableNPCSpawns))
			Hk::Admin::ChangeNPCSpawn(true); // the load is too high
		else
			Hk::Admin::ChangeNPCSpawn(false);
	}
	CATCH_HOOK({})
}
