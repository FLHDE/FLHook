/**
 * @date Jan, 2023
 * @author Raikkonen
 * @defgroup Betting Betting
 * @brief
 * A plugin that allows players to place bets and then duel, the winner getting the pot. Everyone pays when they join.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - duel <amount> - Create a duel request to the targeted player. Winner gets the pot.
 * - duel accept - Accepts the current duel request.
 * - duel cancel - Cancel the current duel request, or give up.
 * - ffa <amount> - Create an ffa and send an invite to everyone in the system. Winner gets the pot.
 * - ffa accept - Accept the current ffa request.
 * - ffa cancel - Leave the ffa.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */

#include "Betting.h"

namespace Plugins::Betting
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	static std::wstring GetName(ClientId client)
	{
		return ToWChar(Players.GetActiveCharacterName(client));
	}

	/// Pays out what several players have paid. This is not done in one go, because all of it could be more than the server can add at once.
	static void PayOut(ClientId client, uint amount, uint times)
	{
		for (uint i = 0; i < times; i++)
			Hk::Player::AddCash(client, amount);
	}

	static void EndFreeForAll(const FreeForAll& freeForAll, ClientId winner)
	{
		if (!Hk::Client::IsValidClientID(winner))
			return;

		PayOut(winner, freeForAll.entryAmount, freeForAll.entries);
		PrintLocalUserCmdText(winner, std::format(L"{} has won the FFA and receives {} credits.", GetName(winner), ToMoneyStr(freeForAll.GetPot())), 100000);
	}

	/// Ends an FFA that nobody has joined. The player who has started it gets the entry back.
	static void CancelFreeForAll(SystemId system, const FreeForAll& freeForAll, ClientId starter)
	{
		PayOut(starter, freeForAll.entryAmount, freeForAll.entries);

		for (const ClientId client : Hk::Client::GetClientsInSystem(system))
			PrintUserCmdText(client, L"The FFA is cancelled, because nobody has joined.");
		PrintUserCmdText(starter, std::format(L"You have your {} credits back.", ToMoneyStr(freeForAll.entryAmount)));
	}

	/** @ingroup Betting
	 * @brief If the player who died is in an FreeForAll, mark them as a loser. Also handles payouts to winner.
	 * @return Whether the player was in one.
	 */
	bool processFFA(ClientId client)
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

			// Is the FreeForAll over?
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

	/** @ingroup Betting
	 * @brief This method is called when a player types /ffa in an attempt to start a pvp event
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

		const SystemId system = Hk::Player::GetSystem(client).value();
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

	/** @ingroup Betting
	 * @brief This method is called when a player types /ffa accept
	 */
	void UserCmd_AcceptFFA(ClientId client)
	{
		if (Hk::Player::GetShip(client).has_error())
		{
			PrintUserCmdText(client, L"You have to be in space.");
			return;
		}

		const auto found = global->freeForAlls.find(Hk::Player::GetSystem(client).value());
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

	/// The duel that this player has started or was challenged to. Nobody can have two.
	static std::list<Duel>::iterator FindDuel(ClientId client)
	{
		return std::ranges::find_if(global->duels, [client](const Duel& duel) { return duel.client == client || duel.client2 == client; });
	}

	/** @ingroup Betting
	 * @brief Removes any duels with this client and handles payouts.
	 * @return Whether there was one.
	 */
	bool ProcessDuel(ClientId client)
	{
		const auto duel = FindDuel(client);
		if (duel == global->duels.end())
			return false;

		if (duel->accepted)
		{
			const ClientId winner = duel->client == client ? duel->client2 : duel->client;
			const auto pot = ToMoneyStr(static_cast<uint64_t>(duel->amount) * 2);
			PrintLocalUserCmdText(winner, std::format(L"{} has won a duel against {} and receives {} credits.", GetName(winner), GetName(client), pot), 10000);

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

	/** @ingroup Betting
	 * @brief This method is called when a player types /duel in an attempt to start a duel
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

	/** @ingroup Betting
	 * @brief This method is called when a player types /duel accept to accept a duel request.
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

	/** @ingroup Betting
	 * @brief This method is called when a player types /ffa cancel to leave a free-for-all.
	 */
	void UserCmdCancelFreeForAll(ClientId client)
	{
		if (!processFFA(client))
			PrintUserCmdText(client, L"You are not in a free-for-all.");
	}

	/** @ingroup Betting
	 * @brief This method is called when a player types /duel cancel to cancel a duel request.
	 */
	void UserCmdCancelDuel(ClientId client)
	{
		if (!ProcessDuel(client))
			PrintUserCmdText(client, L"You are not in a duel.");
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Client command processing
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	const std::vector commands = {
	    PlayerCommand(L"/duel", L"<amount>", UserCmdDuel,
	        L"Challenges the player that you have targeted to a duel. Both of you pay this amount, and the winner gets it all."),
	    PlayerCommand(L"/duel accept", L"", UserCmdAcceptDuel, L"Accepts a duel, and pays the amount."),
	    PlayerCommand(L"/duel cancel", L"", UserCmdCancelDuel, L"Ends a duel. Once it is accepted, you lose it like this."),
	    PlayerCommand(L"/ffa", L"<amount>", UserCmdStartFreeForAll,
	        L"Starts a free-for-all, and invites everyone in the system. Each player pays this amount, and the last one who is alive gets it all."),
	    PlayerCommand(L"/ffa accept", L"", UserCmd_AcceptFFA, L"Joins the free-for-all in this system."),
	    PlayerCommand(L"/ffa cancel", L"", UserCmdCancelFreeForAll, L"Leaves the free-for-all. You don't get your credits back."),
	};

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Hooks
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @ingroup Betting
	 * @brief Hook on DockCall. Players who dock give up. If the base refuses it, or they cancel it, they play on.
	 */
	void DockCall(const uint& ship, [[maybe_unused]] const uint& target, [[maybe_unused]] const int& dockPortIndex, const DOCK_HOST_RESPONSE& response)
	{
		const auto client = Hk::Client::GetClientIdByShip(ship);
		if (response != PROCEED_DOCK || client.has_error())
			return;

		processFFA(client.value());
		ProcessDuel(client.value());
	}

	/** @ingroup Betting
	 * @brief Hook for disconnect. Treats a player as if they died if they were part of a duel
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		processFFA(client);
		ProcessDuel(client);
	}

	/** @ingroup Betting
	 * @brief Hook for char info request (F1). Treats a player as if they died if they were part of a duel
	 */
	void CharacterInfoReq(ClientId& client, [[maybe_unused]] const bool& p2)
	{
		processFFA(client);
		ProcessDuel(client);
	}

	/** @ingroup Betting
	 * @brief Hook for death to kick player out of duel
	 */
	void SendDeathMessage([[maybe_unused]] const std::wstring& message, [[maybe_unused]] const uint& system, ClientId& clientVictim,
	    [[maybe_unused]] const ClientId& clientKiller)
	{
		ProcessDuel(clientVictim);
		processFFA(clientVictim);
	}
} // namespace Plugins::Betting

using namespace Plugins::Betting;

DefaultDllMain();

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Functions to hook
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Betting");
	pi->shortName("betting");
	pi->returnCode(&global->returnCode);
	pi->commands(&commands);
	pi->emplaceHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMessage);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterInfoReq, &CharacterInfoReq);
	pi->emplaceHook(HookedCall::IEngine__DockCall, &DockCall);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
}
