#include "Hooks/Interface.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Gives a player the credits that were added while they were in the character menu or had selected another character.
	 * @param client The player.
	 */
	static void AddPendingCash(ClientId client)
	{
		const std::wstring characterName = ToLower(ToWChar(Players.GetActiveCharacterName(client)));
		auto& pending = ClientInfo[client].moneyFixes;
		const auto entry = std::ranges::find(pending, characterName, &MONEY_FIX::character);
		if (entry == pending.end())
			return;

		Hk::Player::AddCash(characterName, entry->amount);
		pending.erase(entry);
	}

	/**
	 * @brief Tells the admin socket who has docked, and starts to measure how long the player does nothing.
	 * @param baseId The base.
	 * @param client The player.
	 */
	static void BaseEnter__InnerAfter(uint baseId, ClientId client)
	{
		TRY_HOOK
		{
			AddPendingCash(client);

			// For the setting antiBaseIdle
			ClientInfo[client].baseEnterTime = static_cast<uint>(time(nullptr));

			ProcessEvent(std::format(L"baseenter char={} id={} base={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client)),
			    client,
			    Hk::Client::GetBaseNickByID(baseId).value(),
			    Hk::Client::GetPlayerSystem(client).value()));

			if (const wchar_t* activeName = ToWChar(Players.GetActiveCharacterName(client)); activeName)
			{
				// With the name instead of the ID, GetShipValue does not save the character if the name doesn't belong to a player who is online
				const std::wstring characterName = activeName;
				if (const auto value = Hk::Player::GetShipValue(characterName); value.has_value() && value.value() > 2100000000)
				{
					AddLog(
					    LogType::Normal, LogLevel::Err, std::format("Possible corrupt ship charname={} asset_value={}", wstos(characterName), value.value()));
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
		if (!skip)
			CALL_SERVER(Server.BaseEnter(baseId, client));
		BaseEnter__InnerAfter(baseId, client);
		CallPluginsAfter(HookedCall::IServerImpl__BaseEnter, baseId, client);
	}

	/**
	 * @brief Remembers which base a player leaves.
	 * @param baseId The base.
	 * @param client The player.
	 */
	static void BaseExit__Inner(uint baseId, ClientId client)
	{
		TRY_HOOK
		{
			ClientInfo[client].baseEnterTime = 0;
			ClientInfo[client].lastExitedBaseId = baseId;
		}
		CATCH_HOOK({})
	}

	/**
	 * @brief Tells the admin socket who has left a base.
	 * @param baseId The base.
	 * @param client The player.
	 */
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

	/**
	 * @brief Remembers the ship of a player.
	 * @param shipId The ship.
	 * @param client The player.
	 */
	static void PlayerLaunch__Inner(uint shipId, ClientId client)
	{
		TRY_HOOK
		{
			ClientInfo[client].ship = shipId;
			ClientInfo[client].isCruiseActive = false;
			ClientInfo[client].isThrusterActive = false;
			ClientInfo[client].isEngineKilled = false;
			ClientInfo[client].isInTradelane = false;

			AddPendingCash(client);
		}
		CATCH_HOOK({})
	}

	/**
	 * @brief Tells the admin socket who has appeared in space.
	 * @param shipId The ship.
	 * @param client The player.
	 */
	static void PlayerLaunch__InnerAfter([[maybe_unused]] uint shipId, ClientId client)
	{
		TRY_HOOK
		{
			if (!ClientInfo[client].lastExitedBaseId)
			{
				ClientInfo[client].lastExitedBaseId = 1;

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

	/**
	 * @brief Starts the time in which a player can't be damaged, and tells the admin socket who has launched.
	 * @param shipId The ship.
	 */
	static void LaunchComplete__Inner(uint, uint shipId)
	{
		TRY_HOOK
		{
			const auto found = Hk::Client::GetClientIdByShip(shipId);
			if (found.has_error())
				return;

			const ClientId client = found.value();
			ClientInfo[client].spawnTime = Hk::Time::GetUnixMiliseconds(); // for the setting antiDockKill
			ClientInfo[client].isSpawnProtected = FLHookConfig::i()->general.antiDockKill > 0;

			ProcessEvent(std::format(L"launch char={} id={} base={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client)),
			    client,
			    Hk::Client::GetBaseNickByID(ClientInfo[client].lastExitedBaseId).value_or(L""),
			    Hk::Client::GetPlayerSystem(client).value_or(L"")));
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
