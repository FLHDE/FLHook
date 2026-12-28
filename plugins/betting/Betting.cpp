#include "Betting.hpp"

namespace Plugins::Betting
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Finds the name of a player.
	 * @param client The player.
	 * @return The name of the character.
	 */
	static std::wstring GetName(ClientId client)
	{
		return ToWChar(Players.GetActiveCharacterName(client));
	}

	/**
	 * @brief Pays out what several players have paid. This is not done in one go, because all of it could be more than the server can add at once.
	 * @param client The player.
	 * @param amount What each of them has paid.
	 * @param times How many have paid.
	 */
	static void PayOut(ClientId client, uint amount, uint times)
	{
		for (uint i = 0; i < times; i++)
			Hk::Player::AddCash(client, amount);
	}

	/**
	 * @brief Pays the winner of an FFA.
	 * @param freeForAll The FFA.
	 * @param winner The player who is left.
	 */
	static void EndFreeForAll(const FreeForAll& freeForAll, ClientId winner)
	{
		if (!Hk::Client::IsValidClientID(winner))
			return;

		PayOut(winner, freeForAll.entryAmount, freeForAll.entries);
		PrintLocalUserCmdText(winner, std::format(L"{} has won the FFA and receives {} credits.", GetName(winner), ToMoneyStr(freeForAll.GetPot())), 100000);
	}

	/**
	 * @brief Ends an FFA that nobody has joined. The player who has started it gets the entry back.
	 * @param system The system.
	 * @param freeForAll The FFA.
	 * @param starter The player who has started it.
	 */
	static void CancelFreeForAll(SystemId system, const FreeForAll& freeForAll, ClientId starter)
	{
		PayOut(starter, freeForAll.entryAmount, freeForAll.entries);

		for (const ClientId client : Hk::Client::GetClientsInSystem(system))
			PrintUserCmdText(client, L"The FFA is cancelled, because nobody has joined.");
		PrintUserCmdText(starter, std::format(L"You have your {} credits back.", ToMoneyStr(freeForAll.entryAmount)));
	}

	/**
	 * @brief Takes a player out of the FFA, because they have died or given up. Pays the winner if only one is left.
	 * @param client The player.
	 * @return False if they were not in one.
	 */
	bool ProcessFFA(ClientId client)
	{
		const auto isPlaying = [](const auto& contestant) {
			return contestant.second.accepted && !contestant.second.loser;
		};

		bool wasPlaying = false;
		for (auto entry = global->freeForAlls.begin(); entry != global->freeForAlls.end(); ++entry)
		{
			auto& [system, freeForAll] = *entry;
			auto& contestants = freeForAll.contestants;

			const auto contestant = contestants.find(client);
			if (contestant == contestants.end() || !isPlaying(*contestant))
				continue;

			if (freeForAll.entries == 1)
			{
				CancelFreeForAll(system, freeForAll, client);
				global->freeForAlls.erase(entry);
				return true;
			}

			contestant->second.loser = true;
			PrintLocalUserCmdText(client, GetName(client) + L" has been knocked out the FFA.", 100000);

			if (std::ranges::count_if(contestants, isPlaying) == 1)
			{
				EndFreeForAll(freeForAll, std::ranges::find_if(contestants, isPlaying)->first);
				global->freeForAlls.erase(entry);
				return true;
			}
			wasPlaying = true;
		}
		return wasPlaying;
	}

	/**
	 * @brief The command /ffa: starts an FFA in this system.
	 * @param client The player.
	 * @param amount What each player has to pay.
	 */
	void UserCmdStartFreeForAll(ClientId client, Credits amount)
	{
		if (amount == 0)
		{
			PrintUserCmdText(client, L"The amount has to be more than 0.");
			return;
		}

		if (!Hk::Player::CanPay(client, amount))
			return;

		const auto currentSystem = Hk::Player::GetSystem(client);
		if (HasFailed(client, currentSystem))
			return;

		const SystemId system = currentSystem.value();
		if (global->freeForAlls.contains(system))
		{
			PrintUserCmdText(client, L"There is an FFA already happening in this system.");
			return;
		}

		FreeForAll freeForAll;
		for (const ClientId other : Hk::Client::GetClientsInSystem(system))
		{
			freeForAll.contestants[other].accepted = other == client;
			if (other != client)
				PrintUserCmdText(other,
				    std::format(L"{} has started a Free-For-All tournament. Cost to enter is {} credits. Type /ffa accept to enter.",
				        GetName(client),
				        ToMoneyStr(amount.value)));
		}

		if (freeForAll.contestants.size() == 1)
		{
			PrintUserCmdText(client, L"There are no other players in this system.");
			return;
		}

		PrintUserCmdText(client, L"Challenge issued. Waiting for others to accept.");
		freeForAll.entryAmount = amount;
		freeForAll.entries = 1;
		global->freeForAlls[system] = freeForAll;
		Hk::Player::RemoveCash(client, amount);
	}

	/**
	 * @brief The command /ffa accept: joins the free-for-all in the system.
	 * @param client The player.
	 */
	void UserCmdAcceptFFA(ClientId client)
	{
		if (Hk::Player::GetShip(client).has_error())
		{
			PrintUserCmdText(client, L"You have to be in space.");
			return;
		}

		const auto system = Hk::Player::GetSystem(client);
		if (HasFailed(client, system))
			return;

		const auto found = global->freeForAlls.find(system.value());
		if (found == global->freeForAlls.end())
		{
			PrintUserCmdText(client, L"There isn't an FFA in this system. Use /ffa to create one.");
			return;
		}

		auto& freeForAll = found->second;
		if (const auto contestant = freeForAll.contestants.find(client); contestant != freeForAll.contestants.end() && contestant->second.accepted)
		{
			PrintUserCmdText(client, L"You have already accepted the FFA.");
			return;
		}

		if (!Hk::Player::CanPay(client, freeForAll.entryAmount))
			return;

		freeForAll.contestants[client].accepted = true;
		freeForAll.entries++;
		Hk::Player::RemoveCash(client, freeForAll.entryAmount);
		PrintUserCmdText(client, std::format(L"{} credits have been deducted from your Neural Net account.", ToMoneyStr(freeForAll.entryAmount)));
		PrintLocalUserCmdText(
		    client, std::format(L"{} has joined the FFA. Pot is now at {} credits.", GetName(client), ToMoneyStr(freeForAll.GetPot())), 100000);
	}

	/**
	 * @brief Finds the duel that this player has started or was challenged to. Nobody can have two.
	 * @param client The player.
	 * @return The duel, or the end of the list.
	 */
	static std::list<Duel>::iterator FindDuel(ClientId client)
	{
		return std::ranges::find_if(global->duels, [client](const Duel& duel) { return duel.client == client || duel.client2 == client; });
	}

	/**
	 * @brief Ends the duel of a player, because they have died or given up. The other one gets the credits.
	 * @param client The player.
	 * @return False if they had none.
	 */
	bool ProcessDuel(ClientId client)
	{
		const auto duel = FindDuel(client);
		if (duel == global->duels.end())
			return false;

		if (duel->accepted)
		{
			const ClientId winner = duel->client == client ? duel->client2 : duel->client;
			const auto prize = ToMoneyStr(static_cast<uint64_t>(duel->amount) * 2);
			PrintLocalUserCmdText(
			    winner, std::format(L"{} has won a duel against {} and receives {} credits.", GetName(winner), GetName(client), prize), 10000);

			// Both have paid when it was accepted
			PayOut(winner, duel->amount, 2);
		}
		else
		{
			PrintUserCmdText(duel->client, L"Duel cancelled.");
			PrintUserCmdText(duel->client2, L"Duel cancelled.");
		}
		global->duels.erase(duel);
		return true;
	}

	/**
	 * @brief The command /duel: challenges the player who is targeted.
	 * @param client The player.
	 * @param amount What each of them has to pay.
	 */
	void UserCmdDuel(ClientId client, Credits amount)
	{
		const auto target = Hk::Player::GetTargetClientID(client);
		if (target.has_error())
		{
			PrintUserCmdText(client, L"You have not targeted a player.");
			return;
		}

		if (amount == 0)
		{
			PrintUserCmdText(client, L"The amount has to be more than 0.");
			return;
		}

		if (!Hk::Player::CanPay(client, amount))
			return;

		if (FindDuel(target.value()) != global->duels.end())
		{
			PrintUserCmdText(client, L"This player already has an ongoing duel.");
			return;
		}

		if (FindDuel(client) != global->duels.end())
		{
			PrintUserCmdText(client, L"You already have a duel. Type /duel cancel to end it.");
			return;
		}

		global->duels.push_back({client, target.value(), amount, false});
		PrintLocalUserCmdText(
		    client, std::format(L"{} has challenged {} to a duel for {} credits.", GetName(client), GetName(target.value()), ToMoneyStr(amount.value)), 10000);
		PrintUserCmdText(target.value(), L"Type /duel accept to accept. Then both of you pay this amount, and the winner gets it all.");
	}

	/**
	 * @brief The command /duel accept: accepts a duel, and pays the amount.
	 * @param client The player.
	 */
	void UserCmdAcceptDuel(ClientId client)
	{
		if (Hk::Player::GetShip(client).has_error())
		{
			PrintUserCmdText(client, L"You have to be in space.");
			return;
		}

		const auto duel = FindDuel(client);
		if (duel == global->duels.end() || duel->client == client)
		{
			PrintUserCmdText(client, L"Nobody has challenged you. To challenge someone, target them and type /duel <amount>.");
			return;
		}

		if (duel->accepted)
		{
			PrintUserCmdText(client, L"You have already accepted the challenge.");
			return;
		}

		if (!Hk::Player::CanPay(client, duel->amount))
			return;

		// The challenger could have spent the credits since then.
		const ClientId challenger = duel->client;
		if (const auto cash = Hk::Player::GetCash(challenger); cash.has_error() || cash.value() < duel->amount)
		{
			PrintUserCmdText(client, L"The duel is cancelled, because the other player no longer has enough credits.");
			PrintUserCmdText(challenger, L"The duel is cancelled, because you no longer have enough credits.");
			global->duels.erase(duel);
			return;
		}

		duel->accepted = true;
		Hk::Player::RemoveCash(client, duel->amount);
		Hk::Player::RemoveCash(challenger, duel->amount);
		PrintLocalUserCmdText(
		    client, std::format(L"{} has accepted the duel with {} for {} credits.", GetName(client), GetName(challenger), ToMoneyStr(duel->amount)), 10000);
	}

	/**
	 * @brief The command /ffa cancel: leaves the free-for-all, without getting the credits back.
	 * @param client The player.
	 */
	void UserCmdCancelFreeForAll(ClientId client)
	{
		if (!ProcessFFA(client))
			PrintUserCmdText(client, L"You are not in a free-for-all.");
	}

	/**
	 * @brief The command /duel cancel: ends a duel. Who does that after it was accepted has lost it.
	 * @param client The player.
	 */
	void UserCmdCancelDuel(ClientId client)
	{
		if (!ProcessDuel(client))
			PrintUserCmdText(client, L"You are not in a duel.");
	}

	const std::vector commands = {
	    PlayerCommand(L"/duel", L"<amount>", UserCmdDuel,
	        L"Challenges the player that you have targeted to a duel. Both of you pay this amount, and the winner gets it all."),
	    PlayerCommand(L"/duel accept", L"", UserCmdAcceptDuel, L"Accepts a duel, and pays the amount."),
	    PlayerCommand(L"/duel cancel", L"", UserCmdCancelDuel, L"Ends a duel. Once it is accepted, you lose it like this."),
	    PlayerCommand(L"/ffa", L"<amount>", UserCmdStartFreeForAll,
	        L"Starts a free-for-all, and invites everyone in the system. Each player pays this amount, and the last one who is alive gets it all."),
	    PlayerCommand(L"/ffa accept", L"", UserCmdAcceptFFA, L"Joins the free-for-all in this system."),
	    PlayerCommand(L"/ffa cancel", L"", UserCmdCancelFreeForAll, L"Leaves the free-for-all. You don't get your credits back."),
	};

	/**
	 * @brief Players who dock give up. If the base refuses it, or they cancel it, they play on.
	 * @param ship The ship.
	 * @param target The base.
	 * @param dockPortIndex The docking point.
	 * @param response What the base answers.
	 */
	void DockCall(const uint& ship, [[maybe_unused]] const uint& target, [[maybe_unused]] const int& dockPortIndex, const DOCK_HOST_RESPONSE& response)
	{
		const auto client = Hk::Client::GetClientIdByShip(ship);
		if (response != PROCEED_DOCK || client.has_error())
			return;

		ProcessFFA(client.value());
		ProcessDuel(client.value());
	}

	/**
	 * @brief Players who leave the server give up.
	 * @param client The player.
	 * @param state How the connection has ended.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		ProcessFFA(client);
		ProcessDuel(client);
	}

	/**
	 * @brief Players who go to the character menu give up.
	 * @param client The player.
	 * @param unknown Not known.
	 */
	void CharacterInfoReq(ClientId& client, [[maybe_unused]] const bool& unknown)
	{
		ProcessFFA(client);
		ProcessDuel(client);
	}

	/**
	 * @brief Players who die lose.
	 * @param message The message.
	 * @param system The system.
	 * @param clientVictim The player who has died.
	 * @param clientKiller The player who has killed them, if there is one.
	 */
	void SendDeathMessage([[maybe_unused]] const std::wstring& message, [[maybe_unused]] const uint& system, ClientId& clientVictim,
	    [[maybe_unused]] const ClientId& clientKiller)
	{
		ProcessDuel(clientVictim);
		ProcessFFA(clientVictim);
	}
} // namespace Plugins::Betting

using namespace Plugins::Betting;

DefaultDllMain();

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Betting");
	info->SetShortName("betting");
	info->SetDescription("Players can bet credits on a duel, or on a free-for-all with everyone in the system. The winner gets the pot.");
	info->SetReturnCode(&global->returnCode);
	info->SetCommands(&commands);
	info->AddHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMessage);
	info->AddHook(HookedCall::IServerImpl__CharacterInfoReq, &CharacterInfoReq);
	info->AddHook(HookedCall::IEngine__DockCall, &DockCall);
	info->AddHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
}
