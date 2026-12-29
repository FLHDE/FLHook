#include "Hooks/Interface.hpp"
#include "Fixes/Fixes.hpp"
#include "Features/AddressBans.hpp"
#include "Features/ClientInfo.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Refuses players whose ID is too high or still in use.
	 * @param client The player.
	 * @return False if the player can't connect.
	 */
	static bool BeforeOnConnect(ClientId client)
	{
		TRY_HOOK
		{
			// Players who leave in space stay for a while (disconnectDelay), so there can be more IDs in use than players
			const bool isIdTooHigh = client > MAX_CLIENT_ID;
			if (isIdTooHigh)
				AddLog(LogType::Normal, LogLevel::Warn, std::format("Blocked a connection, because its client ID {} is too high", client));

			if (isIdTooHigh || ClientInfo[client].f1DisconnectTime > Hk::Time::GetUnixMiliseconds())
			{
				if (CDPClientProxy* connection = clientProxyArray[client - 1])
					connection->Disconnect();
				return false;
			}

			ClientInfo[client].connects++;
			ClearClientInfo(client);
		}
		CATCH_HOOK({})

		return true;
	}

	/**
	 * @brief Tells the admin socket who has connected.
	 * @param client The player.
	 */
	static void AfterOnConnect(ClientId client)
	{
		TRY_HOOK
		{
			std::wstring ip = Hk::Admin::GetPlayerIP(client);
			ProcessEvent(std::format(L"connect id={} ip={}", client, ip));
		}
		CATCH_HOOK({})
	}

	/** @brief Called when somebody connects to the server. */
	void __stdcall OnConnect(ClientId client)
	{
		LOG_CALL(client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__OnConnect, client);
		if (!BeforeOnConnect(client))
			return;
		if (!skip)
			CALL_SERVER(Server.OnConnect(client));
		AfterOnConnect(client);
		CallPluginsAfter(HookedCall::IServerImpl__OnConnect, client);
	}

	/**
	 * @brief Tells the server that an account is banned, so that it refuses the player. The startup cache keeps it from reading these files itself.
	 * @param login The account that somebody wants to use.
	 */
	static void ReadBan(const SLoginInfo& login)
	{
		st6::wstring id(ToUShort(login.wszAccount));
		const CAccount* account = Players.FindAccountFromName(id);
		std::error_code error;
		if (account && std::filesystem::exists(Hk::Client::GetAccountFolder(account) + "banned", error))
			Players.BanAccount(id, true);
	}

	/**
	 * @brief Checks whether there is room for a player. The last slots of the server are only for players who have a reserved one.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool MayUseSlot(ClientId client)
	{
		return Hk::Client::GetClients().size() <= (Players.GetMaxPlayerCount() - FLHookConfig::Get()->general.reservedSlots) ||
		    Hk::Player::GetReservedSlot(client).value_or(false);
	}

	/**
	 * @brief Checks the address of a player, and loads what they have set with commands.
	 * @param client The player.
	 */
	static void AfterLogin(ClientId client)
	{
		TRY_HOOK
		{
			if (client > MAX_CLIENT_ID)
				return; // OnConnect has refused this player

			if (!Hk::Client::IsValidClientID(client))
				return; // this has kicked them already

			// There is none if somebody else has logged in to the same account at the same time
			CAccount* account = Players.FindAccountFromClientID(client);
			if (account && !account->wszAccId)
			{
				account->ForceLogout();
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

			AddConnectLog(client, ToNarrow(ip));
		}
		CATCH_HOOK({
			CAccount* account = Players.FindAccountFromClientID(client);
			if (account)
				account->ForceLogout();
		})
	}

	/** @brief Called when a player logs in to an account. */
	void __stdcall Login(SLoginInfo const& loginInfo, ClientId client)
	{
		LOG_CALL(loginInfo, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__Login, loginInfo, client))
		{
			ReadBan(loginInfo);
			CALL_SERVER(Server.Login(loginInfo, client));
		}
		AfterLogin(client);
		if (TempBanManager::Get()->CheckIfTempBanned(client))
		{
			Hk::Player::Kick(client);
			return;
		}
		CallPluginsAfter(HookedCall::IServerImpl__Login, loginInfo, client);
	}

	/**
	 * @brief Forgets the player, and tells the admin socket who has left.
	 * @param client The player.
	 */
	static void BeforeDisConnect(ClientId client, EFLConnection)
	{
		if (client <= MAX_CLIENT_ID && client > 0 && !ClientInfo[client].isDisconnected)
		{
			ClientInfo[client].isDisconnected = true;
			ClientInfo[client].moneyFixes.clear();
			ClientInfo[client].tradePartner = 0;
			Fixes::AbortMission(client);

			const auto* characterName = ToWCharSafe(Players.GetActiveCharacterName(client));
			ProcessEvent(std::format(L"disconnect char={} id={}", characterName, client));
		}
	}

	/** @brief Called when a player leaves the server. */
	void __stdcall DisConnect(ClientId client, EFLConnection connection)
	{
		LOG_CALL(client, connection);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__DisConnect, client, connection);
		BeforeDisConnect(client, connection);
		if (!skip)
			CALL_SERVER(Server.DisConnect(client, connection));
		if (client <= MAX_CLIENT_ID)
			ClientInfo[client].ship = 0;
		CallPluginsAfter(HookedCall::IServerImpl__DisConnect, client, connection);
	}
} // namespace IServerImplHook
