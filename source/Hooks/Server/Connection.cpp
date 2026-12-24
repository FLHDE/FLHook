#include "Hooks/Interface.hpp"
#include "Features/AddressBans.hpp"
#include "Features/ClientInfo.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Refuses players whose ID is too high or still in use.
	 * @param client The player.
	 * @return False if the player can't connect.
	 */
	static bool OnConnect__Inner(ClientId client)
	{
		TRY_HOOK
		{
			// Players who leave in space stay for a while (disconnectDelay), so there can be more IDs in use than players
			const bool isIdTooHigh = client > MaxClientId;
			if (isIdTooHigh)
				AddLog(LogType::Normal, LogLevel::Warn, std::format("INFO: Blocking connect in {} due to invalid id, id={}", __FUNCTION__, client));

			if (isIdTooHigh || ClientInfo[client].tmF1TimeDisconnect > Hk::Time::GetUnixMiliseconds())
			{
				if (CDPClientProxy* connection = clientProxyArray[client - 1])
					connection->Disconnect();
				return false;
			}

			ClientInfo[client].iConnects++;
			ClearClientInfo(client);
		}
		CATCH_HOOK({})

		return true;
	}

	/**
	 * @brief Tells the admin socket who has connected.
	 * @param client The player.
	 */
	static void OnConnect__InnerAfter(ClientId client)
	{
		TRY_HOOK
		{
			std::wstring ip = Hk::Admin::GetPlayerIP(client);
			ProcessEvent(std::format(L"connect id={} ip={}", client, ip));
		}
		CATCH_HOOK({})
	}

	void __stdcall OnConnect(ClientId client)
	{
		LOG_CALL(client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__OnConnect, client);
		if (!OnConnect__Inner(client))
			return;
		if (!skip)
			CALL_SERVER(Server.OnConnect(client));
		OnConnect__InnerAfter(client);
		CallPluginsAfter(HookedCall::IServerImpl__OnConnect, client);
	}

	/**
	 * @brief Kicks a player who is banned. The startup cache keeps the server from reading these files itself.
	 * @param client The player.
	 * @return False if the player is banned.
	 */
	static bool Login__InnerBefore(ClientId client)
	{
		CAccount* acc = Players.FindAccountFromClientID(client);
		std::error_code error;
		if (!acc || !std::filesystem::exists(Hk::Client::GetAccountFolder(acc) + "banned", error))
			return true;

		st6::wstring flStr(ToUShort(acc->wszAccId));
		Players.BanAccount(flStr, true);

		acc->ForceLogout();
		return false;
	}

	/**
	 * @brief Checks whether there is room for a player. The last slots of the server are only for players who have a reserved one.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool MayUseSlot(ClientId client)
	{
		return Hk::Client::GetClients().size() <= (Players.GetMaxPlayerCount() - FLHookConfig::i()->general.reservedSlots) ||
		    Hk::Player::GetReservedSlot(client).value_or(false);
	}

	/**
	 * @brief Checks the address of a player, and loads what they have set with commands.
	 * @param client The player.
	 */
	static void Login__InnerAfter(ClientId client)
	{
		TRY_HOOK
		{
			if (client > MaxClientId)
				return; // OnConnect has refused this player

			if (!Hk::Client::IsValidClientID(client))
				return; // this has kicked them already

			// There is none if somebody else has logged in to the same account at the same time
			CAccount* acc = Players.FindAccountFromClientID(client);
			if (acc && !acc->wszAccId)
			{
				acc->ForceLogout();
				return;
			}

			const auto ip = Hk::Admin::GetPlayerIP(client);
			AddressBans::CheckAddress(client, ip);

			if (!MayUseSlot(client))
			{
				Hk::Player::Kick(client);
				return;
			}

			LoadUserSettings(client);

			AddConnectLog(client, wstos(ip));
		}
		CATCH_HOOK({
			CAccount* acc = Players.FindAccountFromClientID(client);
			if (acc)
				acc->ForceLogout();
		})
	}

	void __stdcall Login(SLoginInfo const& li, ClientId client)
	{
		LOG_CALL(li, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__Login, li, client) && Login__InnerBefore(client))
			CALL_SERVER(Server.Login(li, client));
		Login__InnerAfter(client);
		if (TempBanManager::i()->CheckIfTempBanned(client))
		{
			Hk::Player::Kick(client);
			return;
		}
		CallPluginsAfter(HookedCall::IServerImpl__Login, li, client);
	}

	/**
	 * @brief Forgets the player, and tells the admin socket who has left.
	 * @param client The player.
	 */
	static void DisConnect__Inner(ClientId client, EFLConnection)
	{
		if (client <= MaxClientId && client > 0 && !ClientInfo[client].bDisconnected)
		{
			ClientInfo[client].bDisconnected = true;
			ClientInfo[client].lstMoneyFix.clear();
			ClientInfo[client].iTradePartner = 0;

			const auto* charName = ToWCharSafe(Players.GetActiveCharacterName(client));
			ProcessEvent(std::format(L"disconnect char={} id={}", charName, client));
		}
	}

	void __stdcall DisConnect(ClientId client, EFLConnection conn)
	{
		LOG_CALL(client, conn);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__DisConnect, client, conn);
		DisConnect__Inner(client, conn);
		if (!skip)
			CALL_SERVER(Server.DisConnect(client, conn));
		CallPluginsAfter(HookedCall::IServerImpl__DisConnect, client, conn);
	}
} // namespace IServerImplHook
