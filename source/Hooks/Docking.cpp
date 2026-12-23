#include "Hooks/Interface.hpp"

namespace IServerImplHook
{
	static void BaseEnter__Inner(uint baseId, ClientId client)
	{
	}

	static void BaseEnter__InnerAfter(uint baseId, ClientId client)
	{
		TRY_HOOK
		{
			// adjust cash, this is necessary when cash was added while use was in
			// charmenu/had other char selected
			std::wstring charName = ToLower(ToWChar(Players.GetActiveCharacterName(client)));
			for (const auto& i : ClientInfo[client].lstMoneyFix)
			{
				if (i.character == charName)
				{
					Hk::Player::AddCash(charName, i.uAmount);
					ClientInfo[client].lstMoneyFix.remove(i);
					break;
				}
			}

			// anti base-idle
			ClientInfo[client].iBaseEnterTime = static_cast<uint>(time(0));

			// event
			ProcessEvent(std::format(L"baseenter char={} id={} base={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client)),
			    client,
			    Hk::Client::GetBaseNickByID(baseId).value(),
			    Hk::Client::GetPlayerSystem(client).value()));

			// print to log if the char has too much money
			if (const wchar_t* wszCharname = (const wchar_t*)Players.GetActiveCharacterName(client); wszCharname)
			{
				// Pass the character name, not the client id, to preserve the
				// original code path: with a name, ExtractClientID resolves it
				// and skips SaveChar when the name can't be mapped to a client.
				const std::wstring charname = wszCharname;
				if (const auto value = Hk::Player::GetShipValue(charname); value.has_value() && value.value() > 2100000000)
				{
					AddLog(LogType::Normal, LogLevel::Err, std::format("Possible corrupt ship charname={} asset_value={}", wstos(charname), value.value()));
				}
			}
		}
		CATCH_HOOK({})
	}

	void __stdcall BaseEnter(uint baseId, ClientId client)
	{
		LOG_CALL(baseId, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__BaseEnter, baseId, client);
		CHECK_FOR_DISCONNECT;
		BaseEnter__Inner(baseId, client);
		if (!skip)
			CALL_SERVER(Server.BaseEnter(baseId, client));
		BaseEnter__InnerAfter(baseId, client);
		CallPluginsAfter(HookedCall::IServerImpl__BaseEnter, baseId, client);
	}

	static void BaseExit__Inner(uint baseId, ClientId client)
	{
		TRY_HOOK
		{
			ClientInfo[client].iBaseEnterTime = 0;
			ClientInfo[client].iLastExitedBaseId = baseId;
		}
		CATCH_HOOK({})
	}

	static void BaseExit__InnerAfter(uint baseId, ClientId client)
	{
		TRY_HOOK
		{
			ProcessEvent(std::format(L"baseexit char={} id={} base={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client)),
			    client,
			    Hk::Client::GetBaseNickByID(baseId).value(),
			    Hk::Client::GetPlayerSystem(client).value()));
		}
		CATCH_HOOK({})
	}

	void __stdcall BaseExit(uint baseId, ClientId client)
	{
		LOG_CALL(baseId, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__BaseExit, baseId, client);
		CHECK_FOR_DISCONNECT;
		BaseExit__Inner(baseId, client);
		if (!skip)
			CALL_SERVER(Server.BaseExit(baseId, client));
		BaseExit__InnerAfter(baseId, client);
		CallPluginsAfter(HookedCall::IServerImpl__BaseExit, baseId, client);
	}

	static void PlayerLaunch__Inner(uint shipId, ClientId client)
	{
		TRY_HOOK
		{
			ClientInfo[client].ship = shipId;
			ClientInfo[client].bCruiseActivated = false;
			ClientInfo[client].bThrusterActivated = false;
			ClientInfo[client].bEngineKilled = false;
			ClientInfo[client].bTradelane = false;

			// adjust cash, this is necessary when cash was added while use was in
			// charmenu/had other char selected
			std::wstring charName = ToLower(ToWChar(Players.GetActiveCharacterName(client)));
			for (const auto& i : ClientInfo[client].lstMoneyFix)
			{
				if (i.character == charName)
				{
					Hk::Player::AddCash(charName, i.uAmount);
					ClientInfo[client].lstMoneyFix.remove(i);
					break;
				}
			}
		}
		CATCH_HOOK({})
	}

	static void PlayerLaunch__InnerAfter([[maybe_unused]] uint shipId, ClientId client)
	{
		TRY_HOOK
		{
			if (!ClientInfo[client].iLastExitedBaseId)
			{
				ClientInfo[client].iLastExitedBaseId = 1;

				// event
				ProcessEvent(std::format(L"spawn char={} id={} system={}",
				    ToWCharSafe(Players.GetActiveCharacterName(client)),
				    client,
				    Hk::Client::GetPlayerSystem(client).value()));
			}
		}
		CATCH_HOOK({})
	}

	void __stdcall PlayerLaunch(uint shipId, ClientId client)
	{
		LOG_CALL(shipId, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__PlayerLaunch, shipId, client);
		CHECK_FOR_DISCONNECT;
		PlayerLaunch__Inner(shipId, client);
		if (!skip)
			CALL_SERVER(Server.PlayerLaunch(shipId, client));
		PlayerLaunch__InnerAfter(shipId, client);
		CallPluginsAfter(HookedCall::IServerImpl__PlayerLaunch, shipId, client);
	}

	static void LaunchComplete__Inner(uint, uint shipId)
	{
		TRY_HOOK
		{
			ClientId client = Hk::Client::GetClientIdByShip(shipId).value();
			if (client)
			{
				ClientInfo[client].tmSpawnTime = Hk::Time::GetUnixMiliseconds(); // save for anti-dockkill
				// is there spawnprotection?
				if (FLHookConfig::i()->general.antiDockKill > 0)
					ClientInfo[client].bSpawnProtected = true;
				else
					ClientInfo[client].bSpawnProtected = false;
			}

			// event
			ProcessEvent(std::format(L"launch char={} id={} base={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client)),
			    client,
			    Hk::Client::GetBaseNickByID(ClientInfo[client].iLastExitedBaseId).value(),
			    Hk::Client::GetPlayerSystem(client).value()));
		}
		CATCH_HOOK({})
	}

	void __stdcall LaunchComplete(uint baseId, uint shipId)
	{
		LOG_CALL(baseId, shipId);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__LaunchComplete, baseId, shipId);
		LaunchComplete__Inner(baseId, shipId);
		if (!skip)
			CALL_SERVER(Server.LaunchComplete(baseId, shipId));
		CallPluginsAfter(HookedCall::IServerImpl__LaunchComplete, baseId, shipId);
	}
} // namespace IServerImplHook
