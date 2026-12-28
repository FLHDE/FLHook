#include "Hooks/Interface.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Checks whether a player has what they sell, and bans those who don't.
	 * @param sellInfo The good.
	 * @param client The player.
	 * @return False if it must not be sold.
	 */
	static bool BeforeGFGoodSell(const SGFGoodSellInfo& sellInfo, ClientId client)
	{
		TRY_HOOK
		{
			// Nobody can sell more than they have

			int remainingHoldSize = 0;
			const auto cargoList = Hk::Player::EnumCargo(client, remainingHoldSize);
			if (cargoList.has_error())
				return false;

			bool legalSell = false;
			for (const auto& cargo : cargoList.value())
			{
				if (cargo.archId == sellInfo.iArchId)
				{
					legalSell = true;
					if (abs(sellInfo.iCount) > cargo.count)
					{
						const auto* characterName = ToWChar(Players.GetActiveCharacterName(client));
						AddCheaterLog(characterName, std::format("Sold more good than possible item={} count={}", sellInfo.iArchId, sellInfo.iCount));

						Hk::Message::MsgU(std::format(L"Possible cheating detected ({})", characterName));
						Hk::Player::Ban(client, true);
						Hk::Player::Kick(client);
						return false;
					}
					break;
				}
			}
			if (!legalSell)
			{
				const auto* characterName = ToWChar(Players.GetActiveCharacterName(client));
				AddCheaterLog(characterName, std::format("Sold good player does not have (buggy test), item={}", sellInfo.iArchId));

				return false;
			}
		}
		CATCH_HOOK({
			AddLog(LogType::Normal,
			    LogLevel::Err,
			    std::format("Exception in {} (client={} ({}))", __FUNCTION__, client, ToNarrow(Hk::Client::GetCharacterNameByID(client).value_or(L""))));
		})

		return true;
	}

	void __stdcall GFGoodSell(SGFGoodSellInfo const& sellInfo, ClientId client)
	{
		LOG_CALL(sellInfo, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__GFGoodSell, sellInfo, client);
		CHECK_FOR_DISCONNECT;
		if (!BeforeGFGoodSell(sellInfo, client))
			return;
		if (!skip)
			CALL_SERVER(Server.GFGoodSell(sellInfo, client));
		CallPluginsAfter(HookedCall::IServerImpl__GFGoodSell, sellInfo, client);
	}

	/**
	 * @brief Remembers who trades with whom.
	 * @param client1 The first player.
	 * @param client2 The second player.
	 */
	static void BeforeInitiateTrade(ClientId client1, ClientId client2)
	{
		if (client1 <= MAX_CLIENT_ID && client2 <= MAX_CLIENT_ID)
		{
			ClientInfo[client1].tradePartner = client2;
			ClientInfo[client2].tradePartner = client1;
		}
	}

	void __stdcall InitiateTrade(ClientId client1, ClientId client2)
	{
		LOG_CALL(client1, client2);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__InitiateTrade, client1, client2);
		BeforeInitiateTrade(client1, client2);
		if (!skip)
			CALL_SERVER(Server.InitiateTrade(client1, client2));
		CallPluginsAfter(HookedCall::IServerImpl__InitiateTrade, client1, client2);
	}

	/**
	 * @brief Saves both players after a trade, so that nobody can win anything by crashing the server.
	 * @param client The player.
	 * @param accepted Whether both have agreed.
	 */
	static void AfterTerminateTrade(ClientId client, int accepted)
	{
		TRY_HOOK
		{
			if (accepted)
			{ // Otherwise both could have the items if the server crashes now
				Hk::Player::SaveChar(client);
				if (ClientInfo[client].tradePartner)
					Hk::Player::SaveChar(ClientInfo[client].tradePartner);
			}

			if (ClientInfo[client].tradePartner)
				ClientInfo[ClientInfo[client].tradePartner].tradePartner = 0;
			ClientInfo[client].tradePartner = 0;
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
		AfterTerminateTrade(client, accepted);
		CallPluginsAfter(HookedCall::IServerImpl__TerminateTrade, client, accepted);
	}
} // namespace IServerImplHook
