#include "DeathPenalty.h"

namespace Plugins::DeathPenalty
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	const std::wstring HIDE_NOTICE = L"death_penalty.hide_notice"; // in the file of the character

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();

		global->excludedSystems = CreateIDs(global->config.excludedSystems);

		global->shipPenalties.clear();
		for (const auto& [ship, penalty] : global->config.shipPenalties)
			global->shipPenalties[CreateID(ship.c_str())] = penalty;
	}

	/**
	 * @brief Checks whether players lose anything at all, at least with some ships.
	 * @return True if that is the case.
	 */
	static bool HasPenalty()
	{
		return global->config.penalty > 0.0f || std::ranges::any_of(global->shipPenalties, [](const auto& ship) { return ship.second > 0.0f; });
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->MapClients.erase(client);
	}

	/**
	 * @brief Checks whether a player is in a system without a death penalty.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	bool IsInExcludedSystem(ClientId client)
	{
		SystemId iSystemId = Hk::Player::GetSystem(client).value();
		return std::ranges::find(global->excludedSystems, iSystemId) != global->excludedSystems.end();
	}

	/**
	 * @brief Finds how much of its value a player loses with their ship.
	 * @param client The player.
	 * @return A number from 0 to 1.
	 */
	float GetPenalty(ClientId client)
	{
		const auto ship = global->shipPenalties.find(Hk::Player::GetShipID(client).value());
		return (ship == global->shipPenalties.end() ? global->config.penalty : ship->second) / 100.0f;
	}

	/**
	 * @brief Tells a player who undocks how much they would lose.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		if (HasPenalty())
		{
			if (!IsInExcludedSystem(client))
			{
				auto shipValue = Hk::Player::GetShipValue(client);
				if (shipValue.has_error())
				{
					Console::ConWarn(std::format("Unable to get ship value of undocking player: {}", wstos(Hk::Err::ErrGetText(shipValue.error()))));
					return;
				}

				const auto cash = Hk::Player::GetCash(client);
				if (cash.has_error())
				{
					Console::ConWarn(std::format("Unable to get cash of undocking player: {}", wstos(Hk::Err::ErrGetText(cash.error()))));
					return;
				}

				auto dpCredits = static_cast<uint>(static_cast<float>(shipValue.value()) * GetPenalty(client));
				if (cash < dpCredits)
					dpCredits = cash.value();

				global->MapClients[client].DeathPenaltyCredits = dpCredits;

				if (global->MapClients[client].bDisplayDPOnLaunch)
					PrintUserCmdText(client,
					    std::format(L"Notice: the death penalty for your ship will be {} credits. Type /dp for more information.",
					        ToMoneyStr(global->MapClients[client].DeathPenaltyCredits)));
			}
			else
				global->MapClients[client].DeathPenaltyCredits = 0;
		}
	}

	/**
	 * @brief Reads what the player has chosen with /dp on or off.
	 * @param client The player.
	 */
	void LoadUserCharSettings(ClientId& client)
	{
		global->MapClients[client] = {!Hk::Ini::GetCharacterIniBool(client, HIDE_NOTICE)};
	}

	/**
	 * @brief Takes the credits from a player who has died.
	 * @param client The player.
	 * @param iKillerId The player who has killed them, who can get a part of it.
	 */
	void PenalizeDeath(ClientId client, uint iKillerId)
	{
		if (!HasPenalty())
			return;

		if (client != UINT_MAX && !IsInExcludedSystem(client))
		{
			const auto cash = Hk::Player::GetCash(client);
			if (cash.has_error())
			{
				Console::ConWarn("Unable to get cash from client.");
				return;
			}

			uint cashOwed = global->MapClients[client].DeathPenaltyCredits;

			// Nobody can lose more than they have
			cashOwed = std::min(cashOwed, cash.value());

			if (iKillerId && global->config.killerShare > 0.0f)
			{
				auto killerReward = static_cast<uint>(static_cast<float>(cashOwed) * global->config.killerShare / 100.0f);
				if (killerReward)
				{
					Hk::Player::AddCash(iKillerId, killerReward);
					PrintUserCmdText(iKillerId,
					    std::format(L"Death penalty: given {} credits from {}'s death penalty.",
					        ToMoneyStr(killerReward),
					        Hk::Client::GetCharacterNameByID(client).value()));
				}
			}

			if (cashOwed)
			{
				PrintUserCmdText(client, L"Death penalty: charged " + ToMoneyStr(cashOwed) + L" credits.");
				Hk::Player::RemoveCash(client, cashOwed);
			}
		}
	}

	/**
	 * @brief Called when a ship was destroyed.
	 * @param damage The damage that has destroyed the ship.
	 * @param ecx The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** ecx, const uint& kill)
	{
		const CShip* ship = Hk::Player::CShipFromShipDestroyed(ecx);
		if (const ClientId victim = ship->GetOwnerPlayer(); victim && kill)
			PenalizeDeath(victim, Hk::Player::GetKiller(*damage, ship));
	}

	/**
	 * @brief The command /dp: without an argument it tells how much the player would lose.
	 * @param client The player.
	 * @param showNotices Whether they want to be told each time they undock.
	 */
	void UserCmd_DP(ClientId client, std::optional<bool> showNotices)
	{
		if (!HasPenalty())
		{
			PrintUserCmdText(client, L"There is no death penalty on this server.");
			return;
		}

		if (showNotices)
		{
			global->MapClients[client].bDisplayDPOnLaunch = *showNotices;
			Hk::Ini::SetCharacterIni(client, HIDE_NOTICE, *showNotices ? L"false" : L"true");
			PrintUserCmdText(client, *showNotices ? L"Death penalty notices enabled." : L"Death penalty notices disabled.");
			return;
		}

		PrintUserCmdText(client, L"The death penalty is charged immediately when you die.");
		if (IsInExcludedSystem(client))
		{
			PrintUserCmdText(client, L"You don't have to pay the death penalty because you are in a specific system.");
			return;
		}

		const auto shipValue = Hk::Player::GetShipValue(client);
		if (shipValue.has_error())
		{
			PrintUserCmdText(client, Hk::Err::ErrGetText(shipValue.error()));
			return;
		}

		const auto cashOwed = static_cast<uint>(static_cast<float>(shipValue.value()) * GetPenalty(client));
		const uint playerCash = Hk::Player::GetCash(client).value();

		PrintUserCmdText(client, std::format(L"The death penalty for your ship will be {} credits.", ToMoneyStr(std::min(cashOwed, playerCash))));
		PrintUserCmdText(client, L"If you would like to turn off the death penalty notices, run this command with the argument \"off\".");
	}

	const std::vector commands = {
	    PlayerCommand(L"/dp", L"[on/off]", UserCmd_DP, L"Shows the credits you would be charged if you died, or turns the notices about them on or off."),
	};
} // namespace Plugins::DeathPenalty

using namespace Plugins::DeathPenalty;

REFL_AUTO(type(Config),
    field(penalty, AttrMin {0.0f}, AttrMax {100.0f},
        AttrHelp("How much of what they are worth players lose when they die, in percent. For example 5. They never lose more credits than they have.")),
    field(killerShare, AttrMin {0.0f}, AttrMax {100.0f}, AttrHelp("How much of what the victim loses the killer gets, in percent.")),
    field(excludedSystems, AttrPick(GameList::Systems), AttrHelp("Dying costs nothing in these systems.")),
    field(shipPenalties, AttrPick(GameList::Ships), AttrColumns("Ship", "Penalty"),
        AttrHelp("Ships that cost more or less to lose. They have this penalty in place of the normal one, in percent.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Death Penalty");
	pi->shortName("death_penalty");
	pi->description("Players lose credits when they die, depending on what their ship is worth. Their killer can get a part of it.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::FLHook__LoadCharacterSettings, &LoadUserCharSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
}
