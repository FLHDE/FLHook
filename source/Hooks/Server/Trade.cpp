#include "Hooks/Interface.hpp"
#include "Fixes/Fixes.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Remembers to save a character in one minute, because its cargo has changed. Otherwise somebody else could have it too after a crash.
	 * @param client The player.
	 */
	static void SaveSoon(ClientId client)
	{
		if (!ClientInfo[client].saveTime)
			ClientInfo[client].saveTime = Hk::Time::GetUnixMiliseconds() + 60000;
	}

	/** @brief Called when a player picks up something in space. */
	void __stdcall TractorObjects(ClientId client, XTractorObjects const& objects)
	{
		LOG_CALL(client, objects);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__TractorObjects, client, objects);
		CHECK_FOR_DISCONNECT;
		SaveSoon(client);
		if (!skip)
			CALL_SERVER(Server.TractorObjects(client, objects));
		CallPluginsAfter(HookedCall::IServerImpl__TractorObjects, client, objects);
	}

	/** @brief Called when a player drops cargo. */
	void __stdcall JettisonCargo(ClientId client, XJettisonCargo const& cargo)
	{
		LOG_CALL(client, cargo);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__JettisonCargo, client, cargo);
		CHECK_FOR_DISCONNECT;
		SaveSoon(client);
		if (!skip)
			CALL_SERVER(Server.JettisonCargo(client, cargo));
		CallPluginsAfter(HookedCall::IServerImpl__JettisonCargo, client, cargo);
	}

	/** @brief Called when the equipment of a player changes, for example because they have bought a ship. */
	void __stdcall ReqEquipment(EquipDescList const& equipment, ClientId client)
	{
		LOG_CALL(equipment, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__ReqEquipment, equipment, client))
		{
			Fixes::RemoveExcessNanobots(const_cast<EquipDescList&>(equipment), client);
			CALL_SERVER(Server.ReqEquipment(equipment, client));
		}
		CallPluginsAfter(HookedCall::IServerImpl__ReqEquipment, equipment, client);
	}

	/** @brief Called when a player buys something. Plugins are only called after it if the player has really bought it. */
	void __stdcall GFGoodBuy(SGFGoodBuyInfo const& purchase, ClientId client)
	{
		LOG_CALL(purchase, client);
		if (CallPluginsBefore<void>(HookedCall::IServerImpl__GFGoodBuy, purchase, client))
			return;

		bool failed = false;
		Fixes::RememberBoughtShip(purchase, client);
		CALL_SERVER_OR(failed = true, Server.GFGoodBuy(purchase, client));
		if (!failed)
			CallPluginsAfter(HookedCall::IServerImpl__GFGoodBuy, purchase, client);
	}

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

	/** @brief Called when a player sells something. */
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

	/** @brief Called when two players start to trade. */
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

	/** @brief Called when two players finish their trade. */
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
