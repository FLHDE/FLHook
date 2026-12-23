
#include "Features/Timers.hpp"
#include "Features/TempBan.hpp"

/*************************************************************************************************************
check if temporary ban has expired
**************************************************************************************************************/

void TimerTempBanCheck()
{
	const auto* config = FLHookConfig::c();
	if (config->general.tempBansEnabled)
	{
		TempBanManager::i()->ClearFinishedTempBans();
	}
}

/**************************************************************************************************************
check if players should be kicked
**************************************************************************************************************/

/// Kicks the player when their kick time has expired. Returns false if they have none.
static bool IsBeingKicked(ClientId client)
{
	if (!ClientInfo[client].tmKickTime)
		return false;

	if (Hk::Time::GetUnixMiliseconds() >= ClientInfo[client].tmKickTime)
	{
		Hk::Player::Kick(client);
		ClientInfo[client].tmKickTime = 0;
	}
	return true;
}

static void KickIfIdleInBase(ClientId client)
{
	const uint limit = FLHookConfig::c()->general.antiBaseIdle;
	if (!limit)
		return;

	uint baseId = 0;
	pub::Player::GetBase(client, baseId);
	if (baseId && ClientInfo[client].iBaseEnterTime && (time(nullptr) - ClientInfo[client].iBaseEnterTime) >= limit)
	{
		AddKickLog(client, "Base idling");
		Hk::Player::MsgAndKick(client, L"Base idling", 10);
		ClientInfo[client].iBaseEnterTime = 0;
	}
}

static void KickIfIdleInCharMenu(ClientId client)
{
	const uint limit = FLHookConfig::c()->general.antiCharMenuIdle;
	if (!limit)
		return;

	uint& enterTime = ClientInfo[client].iCharMenuEnterTime;
	if (!Hk::Client::IsInCharSelectMenu(client))
	{
		enterTime = 0;
	}
	else if (!enterTime)
	{
		enterTime = static_cast<uint>(time(nullptr));
	}
	else if ((time(nullptr) - enterTime) >= limit)
	{
		AddKickLog(client, "Charmenu idling");
		Hk::Player::Kick(client);
		enterTime = 0;
	}
}

void TimerCheckKick()
{
	CallPluginsBefore(HookedCall::FLHook__TimerCheckKick);

	TRY_HOOK
	{
		// for all players
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;
			if (client < 1 || client > MaxClientId)
				continue;

			if (IsBeingKicked(client))
				continue;

			KickIfIdleInBase(client);
			KickIfIdleInCharMenu(client);
		}
	}
	CATCH_HOOK({})
}

/**************************************************************************************************************
Check if NPC spawns should be disabled
**************************************************************************************************************/

void TimerNPCAndF1Check()
{
	CallPluginsBefore(HookedCall::FLHook__TimerNPCAndF1Check);

	TRY_HOOK
	{
		PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			ClientId client = playerData->iOnlineId;
			if (client < 1 || client > MaxClientId)
				continue;

			if (ClientInfo[client].tmF1Time && (Hk::Time::GetUnixMiliseconds() >= ClientInfo[client].tmF1Time))
			{ // f1
				Server.CharacterInfoReq(client, false);
				ClientInfo[client].tmF1Time = 0;
			}
			else if (ClientInfo[client].tmF1TimeDisconnect && (Hk::Time::GetUnixMiliseconds() >= ClientInfo[client].tmF1TimeDisconnect))
			{
				ulong dataArray[64] = { 0 };
				dataArray[26] = client;
				const auto* disconnect = RC_ADDR(0x93E0);

				__asm {
                    pushad
                    lea ecx, dataArray
                    call [disconnect]
                    popad
				}

				ClientInfo[client].tmF1TimeDisconnect = 0;
				continue;
			}
		}

		const auto* config = FLHookConfig::c();
		if (config->general.disableNPCSpawns && (CoreGlobals::c()->serverLoadInMs >= config->general.disableNPCSpawns))
			Hk::Admin::ChangeNPCSpawn(true); // serverload too high, disable npcs
		else
			Hk::Admin::ChangeNPCSpawn(false);
	}
	CATCH_HOOK({})
}
