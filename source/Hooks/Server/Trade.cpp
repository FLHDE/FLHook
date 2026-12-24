#include "Hooks/Interface.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Checks whether a player has what they sell, and bans those who don't.
	 * @param gsi The good.
	 * @param client The player.
	 * @return False if it must not be sold.
	 */
	static bool GFGoodSell__Inner(const SGFGoodSellInfo& gsi, ClientId client)
	{
		TRY_HOOK
		{
			// Nobody can sell more than they have

			int _ = 0;
			const auto lstCargo = Hk::Player::EnumCargo(client, _);
			bool legalSell = false;
			for (const auto& cargo : lstCargo.value())
			{
				if (cargo.iArchId == gsi.iArchId)
				{
					legalSell = true;
					if (abs(gsi.iCount) > cargo.iCount)
					{
						const auto* charName = ToWChar(Players.GetActiveCharacterName(client));
						AddCheaterLog(charName, std::format("Sold more good than possible item={} count={}", gsi.iArchId, gsi.iCount));

						Hk::Message::MsgU(std::format(L"Possible cheating detected ({})", charName));
						Hk::Player::Ban(client, true);
						Hk::Player::Kick(client);
						return false;
					}
					break;
				}
			}
			if (!legalSell)
			{
				const auto* charName = ToWChar(Players.GetActiveCharacterName(client));
				AddCheaterLog(charName, std::format("Sold good player does not have (buggy test), item={}", gsi.iArchId));

				return false;
			}
		}
		CATCH_HOOK({
			AddLog(LogType::Normal,
			    LogLevel::Err,
			    std::format("Exception in {} (client={} ({}))", __FUNCTION__, client, wstos(Hk::Client::GetCharacterNameByID(client).value_or(L""))));
		})

		return true;
	}

	void __stdcall GFGoodSell(SGFGoodSellInfo const& _genArg1, ClientId client)
	{
		LOG_CALL(_genArg1, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__GFGoodSell, _genArg1, client);
		CHECK_FOR_DISCONNECT;
		if (!GFGoodSell__Inner(_genArg1, client))
			return;
		if (!skip)
			CALL_SERVER(Server.GFGoodSell(_genArg1, client));
		CallPluginsAfter(HookedCall::IServerImpl__GFGoodSell, _genArg1, client);
	}

	/**
	 * @brief Remembers who trades with whom.
	 * @param client1 The first player.
	 * @param client2 The second player.
	 */
	static void InitiateTrade__Inner(ClientId client1, ClientId client2)
	{
		if (client1 <= MaxClientId && client2 <= MaxClientId)
		{
			ClientInfo[client1].iTradePartner = client2;
			ClientInfo[client2].iTradePartner = client1;
		}
	}

	void __stdcall InitiateTrade(ClientId client1, ClientId client2)
	{
		LOG_CALL(client1, client2);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__InitiateTrade, client1, client2);
		InitiateTrade__Inner(client1, client2);
		if (!skip)
			CALL_SERVER(Server.InitiateTrade(client1, client2));
		CallPluginsAfter(HookedCall::IServerImpl__InitiateTrade, client1, client2);
	}

	/**
	 * @brief Saves both players after a trade, so that nobody can win anything by crashing the server.
	 * @param client The player.
	 * @param accepted Whether both have agreed.
	 */
	static void TerminateTrade__InnerAfter(ClientId client, int accepted)
	{
		TRY_HOOK
		{
			if (accepted)
			{ // Otherwise both could have the items if the server crashes now
				Hk::Player::SaveChar(client);
				if (ClientInfo[client].iTradePartner)
					Hk::Player::SaveChar(ClientInfo[client].iTradePartner);
			}

			if (ClientInfo[client].iTradePartner)
				ClientInfo[ClientInfo[client].iTradePartner].iTradePartner = 0;
			ClientInfo[client].iTradePartner = 0;
		}
		CATCH_HOOK({})
	}

	void __stdcall TerminateTrade(ClientId client, int accepted)
	{
		LOG_CALL(client, accepted);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__TerminateTrade, client, accepted);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.TerminateTrade(client, accepted));
		TerminateTrade__InnerAfter(client, accepted);
		CallPluginsAfter(HookedCall::IServerImpl__TerminateTrade, client, accepted);
	}
} // namespace IServerImplHook
