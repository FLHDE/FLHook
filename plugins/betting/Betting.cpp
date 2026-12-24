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
		const std::wstring name = ToWChar(Players.GetActiveCharacterName(winner));
		PrintLocalUserCmdText(winner, std::format(L"{} has won the FFA and receives {} credits.", name, ToMoneyStr(freeForAll.GetPot())), 100000);
	}

	/// Ends an FFA that nobody has joined. The player who has started it gets the entry back.
	static void CancelFreeForAll(SystemId system, const FreeForAll& freeForAll, ClientId starter)
	{
		PayOut(starter, freeForAll.entryAmount, freeForAll.entries);

		struct PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			const ClientId client = playerData->iOnlineId;
			if (Hk::Player::GetSystem(client) == system)
				PrintUserCmdText(client, L"The FFA is cancelled, because nobody has joined.");
		}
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
			PrintLocalUserCmdText(client, std::wstring(ToWChar(Players.GetActiveCharacterName(client))) + L" has been knocked out the FFA.", 100000);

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
		// Check its a valid amount of cash
		if (amount == 0)
		{
			PrintUserCmdText(client, L"The amount has to be more than 0.");
			return;
		}

		// Check the player can afford it
		std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
		const auto cash = Hk::Player::GetCash(client);
		if (cash.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
			return;
		}
		if (amount > 0 && cash.value() < amount)
		{
			PrintUserCmdText(client, L"You don't have enough credits to create this FFA.");
			return;
		}

		// Get the player's current system and location in the system.
		SystemId systemId = Hk::Player::GetSystem(client).value();

		// Look in FreeForAll map, is an ffa happening in this system already?
		// If system doesn't have an ongoing ffa
		if (!global->freeForAlls.contains(systemId))
		{
			// Get a list of other players in the system
			// Add them and the player into the ffa map
			struct PlayerData* playerData = nullptr;
			while ((playerData = Players.traverse_active(playerData)))
			{
				// Get the this player's current system
				ClientId client2 = playerData->iOnlineId;
				if (Hk::Player::GetSystem(client2) != systemId)
					continue;

				// Add them to the contestants freeForAlls
				global->freeForAlls[systemId].contestants[client2].loser = false;

				if (client == client2)
					global->freeForAlls[systemId].contestants[client2].accepted = true;
				else
				{
					global->freeForAlls[systemId].contestants[client2].accepted = false;
					PrintUserCmdText(client2,
					    std::format(L"{} has started a Free-For-All tournament. Cost to enter is {} credits. Type /ffa accept to enter.",
					        characterName,
					        ToMoneyStr(amount.value)));
				}
			}

			// Are there any other players in this system?
			if (global->freeForAlls[systemId].contestants.size() > 1)
			{
				PrintUserCmdText(client, L"Challenge issued. Waiting for others to accept.");
				global->freeForAlls[systemId].entryAmount = amount;
				global->freeForAlls[systemId].entries = 1;
				Hk::Player::RemoveCash(characterName, amount);
			}
			else
			{
				global->freeForAlls.erase(systemId);
				PrintUserCmdText(client, L"There are no other players in this system.");
			}
		}
		else
			PrintUserCmdText(client, L"There is an FFA already happening in this system.");
	}

	/** @ingroup Betting
	 * @brief This method is called when a player types /ffa accept
	 */
	void UserCmd_AcceptFFA(ClientId client)
	{
		// Is player in space?
		if (Hk::Player::GetShip(client).has_error())
		{
			PrintUserCmdText(client, L"You have to be in space.");
			return;
		}

		// Get the player's current system and location in the system.
		SystemId systemId = Hk::Player::GetSystem(client).value();

		if (!global->freeForAlls.contains(systemId))
		{
			PrintUserCmdText(client, L"There isn't an FFA in this system. Use /ffa to create one.");
		}
		else
		{
			std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

			// Check the player can afford it
			const auto cash = Hk::Player::GetCash(client);
			if (cash.has_error())
			{
				PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
				return;
			}
			if (global->freeForAlls[systemId].entryAmount > 0 && cash.value() < global->freeForAlls[systemId].entryAmount)
			{
				PrintUserCmdText(client, L"You don't have enough credits to join this FFA.");
				return;
			}

			// Accept
			if (!global->freeForAlls[systemId].contestants[client].accepted)
			{
				global->freeForAlls[systemId].contestants[client].accepted = true;
				global->freeForAlls[systemId].contestants[client].loser = false;
				global->freeForAlls[systemId].entries++;
				PrintUserCmdText(
				    client, std::format(L"{} credits have been deducted from your Neural Net account.", ToMoneyStr(global->freeForAlls[systemId].entryAmount)));
				PrintLocalUserCmdText(client,
				    std::format(L"{} has joined the FFA. Pot is now at {} credits.", characterName, ToMoneyStr(global->freeForAlls[systemId].GetPot())),
				    100000);

				// Deduct cash
				Hk::Player::RemoveCash(characterName, global->freeForAlls[systemId].entryAmount);
			}
			else
				PrintUserCmdText(client, L"You have already accepted the FFA.");
		}
	}

	/** @ingroup Betting
	 * @brief Removes any duels with this client and handles payouts.
	 * @return Whether there was one.
	 */
	bool ProcessDuel(ClientId client)
	{
		auto duel = global->duels.begin();
		while (duel != global->duels.end())
		{
			uint clientKiller = 0;

			if (duel->client == client)
				clientKiller = duel->client2;

			if (duel->client2 == client)
				clientKiller = duel->client;

			if (clientKiller == 0)
			{
				duel++;
				continue;
			}

			if (duel->accepted)
			{
				// Get player names
				std::wstring victim = ToWChar(Players.GetActiveCharacterName(client));
				std::wstring killer = ToWChar(Players.GetActiveCharacterName(clientKiller));

				// Prepare and send message
				const auto pot = ToMoneyStr(static_cast<uint64_t>(duel->amount) * 2);
				PrintLocalUserCmdText(clientKiller, std::format(L"{} has won a duel against {} and receives {} credits.", killer, victim, pot), 10000);

				// Both have paid when it was accepted
				PayOut(clientKiller, duel->amount, 2);
			}
			else
			{
				PrintUserCmdText(duel->client, L"Duel cancelled.");
				PrintUserCmdText(duel->client2, L"Duel cancelled.");
			}
			global->duels.erase(duel);
			return true;
		}
		return false;
	}

	/** @ingroup Betting
	 * @brief This method is called when a player types /duel in an attempt to start a duel
	 */
	void UserCmdDuel(ClientId client, Credits amount)
	{
		// Get the object the player is targetting
		const auto targetShip = Hk::Player::GetTarget(client);
		if (targetShip.has_error())
		{
			PrintUserCmdText(client, L"You have not targeted a player.");
			return;
		}

		// Check ship is a player
		const auto clientTarget = Hk::Client::GetClientIdByShip(targetShip.value());
		if (clientTarget.has_error())
		{
			PrintUserCmdText(client, L"You have not targeted a player.");
			return;
		}

		// Check its a valid amount of cash
		if (amount == 0)
		{
			PrintUserCmdText(client, L"The amount has to be more than 0.");
			return;
		}

		std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));

		// Check the player can afford it
		auto const cash = Hk::Player::GetCash(client);
		if (cash.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
			return;
		}
		if (amount > 0 && cash.value() < amount)
		{
			PrintUserCmdText(client, L"You don't have enough credits to issue this challenge.");
			return;
		}

		// Do either players already have a duel?
		for (const auto& duel : global->duels)
		{
			// Target already has a bet
			if (duel.client == clientTarget || duel.client2 == clientTarget)
			{
				PrintUserCmdText(client, L"This player already has an ongoing duel.");
				return;
			}
			// Player already has a bet
			if (duel.client == client || duel.client2 == client)
			{
				PrintUserCmdText(client, L"You already have a duel. Type /duel cancel to end it.");
				return;
			}
		}

		// Create duel
		Duel duel {};
		duel.client = client;
		duel.client2 = clientTarget.value();
		duel.amount = amount;
		duel.accepted = false;
		global->duels.push_back(duel);

		// Message players
		const std::wstring characterName2 = ToWChar(Players.GetActiveCharacterName(clientTarget.value()));
		const auto message = std::format(L"{} has challenged {} to a duel for {} credits.", characterName, characterName2, ToMoneyStr(amount.value));
		PrintLocalUserCmdText(client, message, 10000);
		PrintUserCmdText(clientTarget.value(), L"Type /duel accept to accept. Then both of you pay this amount, and the winner gets it all.");
	}

	/** @ingroup Betting
	 * @brief This method is called when a player types /duel accept to accept a duel request.
	 */
	void UserCmdAcceptDuel(ClientId client)
	{
		// Is player in space?
		if (Hk::Player::GetShip(client).has_error())
		{
			PrintUserCmdText(client, L"You have to be in space.");
			return;
		}

		for (auto& duel : global->duels)
		{
			if (duel.client2 == client)
			{
				// Has player already accepted the bet?
				if (duel.accepted)
				{
					PrintUserCmdText(client, L"You have already accepted the challenge.");
					return;
				}

				// Check the player can afford it
				std::wstring characterName = ToWChar(Players.GetActiveCharacterName(client));
				const auto cash = Hk::Player::GetCash(client);
				if (cash.has_error())
				{
					PrintUserCmdText(client, Hk::Err::ErrGetText(cash.error()));
					return;
				}

				if (cash.value() < duel.amount)
				{
					PrintUserCmdText(client, L"You don't have enough credits to accept this challenge.");
					return;
				}

				// The challenger could have spent the credits since then.
				if (const auto challengerCash = Hk::Player::GetCash(duel.client); challengerCash.has_error() || challengerCash.value() < duel.amount)
				{
					PrintUserCmdText(client, L"The duel is cancelled, because the other player no longer has enough credits.");
					PrintUserCmdText(duel.client, L"The duel is cancelled, because you no longer have enough credits.");
					std::erase_if(global->duels, [client](const Duel& other) { return other.client2 == client; });
					return;
				}

				duel.accepted = true;
				Hk::Player::RemoveCash(client, duel.amount);
				Hk::Player::RemoveCash(duel.client, duel.amount);

				const std::wstring challenger = ToWChar(Players.GetActiveCharacterName(duel.client));
				const auto message = std::format(L"{} has accepted the duel with {} for {} credits.", characterName, challenger, ToMoneyStr(duel.amount));
				PrintLocalUserCmdText(client, message, 10000);
				return;
			}
		}
		PrintUserCmdText(client,
		    L"Nobody has challenged you. To challenge "
		    L"someone, target them and type /duel <amount>.");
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
	 * @brief Hook for dock call. Treats a player as if they died if they were part of a duel
	 */
	int __cdecl DockCall(unsigned int const& ship, [[maybe_unused]] unsigned int const& d, [[maybe_unused]] const int& cancel,
	    [[maybe_unused]] const enum DOCK_HOST_RESPONSE& response)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value() && Hk::Client::IsValidClientID(client.value()))
		{
			processFFA(client.value());
			ProcessDuel(client.value());
		}
		return 0;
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
	pi->mayUnload(true);
	pi->returnCode(&global->returnCode);
	pi->commands(&commands);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMessage);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterInfoReq, &CharacterInfoReq);
	pi->emplaceHook(HookedCall::IEngine__DockCall, &DockCall);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
}
