#include "Hooks/Interface.hpp"
#include "Features/TempBan.hpp"

namespace IServerImplHook
{
	static bool OnConnect__Inner(ClientId client)
	{
		TRY_HOOK
		{
			// If Id is too high due to disconnect buffer time then manually drop
			// the connection.
			if (client > MaxClientId)
			{
				AddLog(LogType::Normal, LogLevel::Warn, std::format("INFO: Blocking connect in {} due to invalid id, id={}", __FUNCTION__, client));
				CDPClientProxy* cdpClient = clientProxyArray[client - 1];
				if (!cdpClient)
					return false;
				cdpClient->Disconnect();
				return false;
			}

			// If this client is in the anti-F1 timeout then force the disconnect.
			if (ClientInfo[client].tmF1TimeDisconnect > Hk::Time::GetUnixMiliseconds())
			{
				// manual disconnect
				CDPClientProxy* cdpClient = clientProxyArray[client - 1];
				if (!cdpClient)
					return false;
				cdpClient->Disconnect();
				return false;
			}

			ClientInfo[client].iConnects++;
			ClearClientInfo(client);
		}
		CATCH_HOOK({})

		return true;
	}

	static void OnConnect__InnerAfter(ClientId client)
	{
		TRY_HOOK
		{
			// event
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

	static bool Login__InnerBefore(const SLoginInfo& li, ClientId client)
	{
		// The startup cache disables reading of the banned file. Check this manually on
		// login and boot the player if they are banned.

		CAccount* acc = Players.FindAccountFromClientID(client);
		if (acc)
		{
			std::wstring dir = Hk::Client::GetAccountDirName(acc);

			char szDataPath[MAX_PATH];
			GetUserDataPath(szDataPath);

			std::string path = std::string(szDataPath) + "\\Accts\\MultiPlayer\\" + wstos(dir) + "\\banned";

			FILE* file = fopen(path.c_str(), "r");
			if (file)
			{
				fclose(file);

				// Ban the player
				st6::wstring flStr((ushort*)acc->wszAccId);
				Players.BanAccount(flStr, true);

				// Kick them
				acc->ForceLogout();

				return false;
			}
		}

		return true;
	}

	static bool Login__InnerAfter(const SLoginInfo& li, ClientId client)
	{
		TRY_HOOK
		{
			if (client > MaxClientId)
				return false; // DisconnectDelay bug

			if (!Hk::Client::IsValidClientID(client))
				return false; // player was kicked

			// Kick the player if the account Id doesn't exist. This is caused
			// by a duplicate log on.
			CAccount* acc = Players.FindAccountFromClientID(client);
			if (acc && !acc->wszAccId)
			{
				acc->ForceLogout();
				return false;
			}

			// check for ip ban
			auto ip = Hk::Admin::GetPlayerIP(client);

			for (const auto& ban : FLHookConfig::i()->bans.banWildcardsAndIPs)
			{
				if (Wildcard::Fit(wstos(ban).c_str(), wstos(ip).c_str()))
				{
					AddKickLog(client, wstos(std::format(L"IP/Hostname ban({} matches {})", ip.c_str(), ban.c_str())));
					if (FLHookConfig::i()->bans.banAccountOnMatch)
						Hk::Player::Ban(client, true);
					Hk::Player::Kick(client);
				}
			}

			// resolve
			RESOLVE_IP rip = {client, ClientInfo[client].iConnects, ip};

			EnterCriticalSection(&csIPResolve);
			g_lstResolveIPs.push_back(rip);
			LeaveCriticalSection(&csIPResolve);

			// count players
			PlayerData* playerData = nullptr;
			uint playerCount = 0;
			while ((playerData = Players.traverse_active(playerData)))
				playerCount++;

			if (playerCount > (Players.GetMaxPlayerCount() - FLHookConfig::i()->general.reservedSlots))
			{ // check if player has a reserved slot
				std::wstring dir = Hk::Client::GetAccountDirName(acc);
				std::string userFile = CoreGlobals::c()->accPath + wstos(dir) + "\\flhookuser.ini";

				bool reserved = IniGetB(userFile, "Settings", "ReservedSlot", false);
				if (!reserved)
				{
					Hk::Player::Kick(client);
					return false;
				}
			}

			LoadUserSettings(client);

			AddConnectLog(client, wstos(ip));
		}
		CATCH_HOOK({
			CAccount* acc = Players.FindAccountFromClientID(client);
			if (acc)
				acc->ForceLogout();
			return false;
		})

		return true;
	}

	void __stdcall Login(SLoginInfo const& li, ClientId client)
	{
		LOG_CALL(li, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__Login, li, client) && Login__InnerBefore(li, client))
			CALL_SERVER(Server.Login(li, client));
		Login__InnerAfter(li, client);
		if (TempBanManager::i()->CheckIfTempBanned(client))
		{
			Hk::Player::Kick(client);
			return;
		}
		CallPluginsAfter(HookedCall::IServerImpl__Login, li, client);
	}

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
