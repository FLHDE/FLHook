/**
 * @date Jan, 2023
 * @author Raikkonen
 * @defgroup Betting Betting
 * @brief
 * A plugin that allows players to place bets and then duel, the winner getting the pot.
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

	/// Pays the winner. The winner is 0 if nobody is left.
	static void EndFreeForAll(SystemId system, const FreeForAll& freeForAll, ClientId winner)
	{
		if (Hk::Client::IsValidClientID(winner))
		{
			const std::wstring name = ToWChar(Players.GetActiveCharacterName(winner));
			Hk::Player::AddCash(name, freeForAll.pot);
			PrintLocalUserCmdText(winner, std::format(L"{} has won the FFA and receives {} credits.", name, freeForAll.pot), 100000);
			return;
		}

		struct PlayerData* playerData = nullptr;
		while ((playerData = Players.traverse_active(playerData)))
		{
			const ClientId client = playerData->iOnlineId;
			if (Hk::Player::GetSystem(client) == system)
				PrintUserCmdText(client, L"No one has won the FFA.");
		}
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

			contestant->second.loser = true;
			PrintLocalUserCmdText(client, std::wstring(ToWChar(Players.GetActiveCharacterName(client))) + L" has been knocked out the FFA.", 100000);

			// Is the FreeForAll over?
			if (std::ranges::count_if(contestants, isPlaying) <= 1)
			{
				const auto winner = std::ranges::find_if(contestants, isPlaying);
				EndFreeForAll(system, freeForAll, winner != contestants.end() ? winner->first : 0);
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
					    std::format(
					        L"{} has started a Free-For-All tournament. Cost to enter is {} credits. Type /ffa accept to enter.", characterName, amount.value));
				}
			}

			// Are there any other players in this system?
			if (global->freeForAlls[systemId].contestants.size() > 1)
			{
				PrintUserCmdText(client, L"Challenge issued. Waiting for others to accept.");
				global->freeForAlls[systemId].entryAmount = amount;
				global->freeForAlls[systemId].pot = amount;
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
				global->freeForAlls[systemId].pot = global->freeForAlls[systemId].pot + global->freeForAlls[systemId].entryAmount;
				PrintUserCmdText(client,
				    std::to_wstring(global->freeForAlls[systemId].entryAmount) +
				        L" credits have been deducted from "
				        L"your Neural Net account.");
				const std::wstring msg =
				    characterName + L" has joined the FFA. Pot is now at " + std::to_wstring(global->freeForAlls[systemId].pot) + L" credits.";
				PrintLocalUserCmdText(client, msg, 100000);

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
				const std::wstring msg = std::format(L"{} has won a duel against {} for {} credits.", killer, victim, duel->amount);
				PrintLocalUserCmdText(clientKiller, msg, 10000);

				// Change cash
				Hk::Player::AddCash(killer, duel->amount);
				Hk::Player::RemoveCash(victim, duel->amount);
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
		const std::wstring message = characterName + L" has challenged " + characterName2 + L" to a duel for " + std::to_wstring(amount) + L" credits.";
		PrintLocalUserCmdText(client, message, 10000);
		PrintUserCmdText(clientTarget.value(), L"Type /duel accept to accept.");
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

				duel.accepted = true;
				const std::wstring message = characterName + L" has accepted the duel with " + ToWChar(Players.GetActiveCharacterName(duel.client)) + L" for " +
				    std::to_wstring(duel.amount) + L" credits.";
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
	    PlayerCommand(L"/duel", L"<amount>", UserCmdDuel, L"Challenges the player that you have targeted to a duel. The loser pays this amount to the winner."),
	    PlayerCommand(L"/duel accept", L"", UserCmdAcceptDuel, L"Accepts a duel."),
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
