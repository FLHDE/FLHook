#include "DeathPenalty.hpp"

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
		global->clients.erase(client);
	}

	/**
	 * @brief Checks whether a player is in a system without a death penalty.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	bool IsInExcludedSystem(ClientId client)
	{
		SystemId systemId = Hk::Player::GetSystem(client).value();
		return std::ranges::find(global->excludedSystems, systemId) != global->excludedSystems.end();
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
					Console::ConWarn(std::format("Unable to get ship value of undocking player: {}", ToNarrow(Hk::Err::ErrGetText(shipValue.error()))));
					return;
				}

				const auto cash = Hk::Player::GetCash(client);
				if (cash.has_error())
				{
					Console::ConWarn(std::format("Unable to get cash of undocking player: {}", ToNarrow(Hk::Err::ErrGetText(cash.error()))));
					return;
				}

				auto penalty = static_cast<uint>(static_cast<float>(shipValue.value()) * GetPenalty(client));
				if (cash < penalty)
					penalty = cash.value();

				global->clients[client].deathPenaltyCredits = penalty;

				if (global->clients[client].showPenaltyOnLaunch)
					PrintUserCmdText(client,
					    std::format(L"Notice: the death penalty for your ship will be {} credits. Type /dp for more information.",
					        ToMoneyStr(global->clients[client].deathPenaltyCredits)));
			}
			else
				global->clients[client].deathPenaltyCredits = 0;
		}
	}

	/**
	 * @brief Reads what the player has chosen with /dp on or off.
	 * @param client The player.
	 */
	void LoadUserCharSettings(ClientId& client)
	{
		global->clients[client] = {!Hk::Ini::GetCharacterIniBool(client, HIDE_NOTICE)};
	}

	/**
	 * @brief Takes the credits from a player who has died.
	 * @param client The player.
	 * @param killerId The player who has killed them, who can get a part of it.
	 */
	void PenalizeDeath(ClientId client, uint killerId)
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

			uint cashOwed = global->clients[client].deathPenaltyCredits;

			// Nobody can lose more than they have
			cashOwed = std::min(cashOwed, cash.value());

			if (killerId && global->config.killerShare > 0.0f)
			{
				auto killerReward = static_cast<uint>(static_cast<float>(cashOwed) * global->config.killerShare / 100.0f);
				if (killerReward)
				{
					Hk::Player::AddCash(killerId, killerReward);
					PrintUserCmdText(killerId,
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
	 * @param inspect The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** inspect, const uint& kill)
	{
		const CShip* ship = Hk::Player::CShipFromShipDestroyed(inspect);
		if (const ClientId victim = ship->GetOwnerPlayer(); victim && kill)
			PenalizeDeath(victim, Hk::Player::GetKiller(*damage, ship));
	}

	/**
	 * @brief The command /dp: without an argument it tells how much the player would lose.
	 * @param client The player.
	 * @param showNotices Whether they want to be told each time they undock.
	 */
	void UserCmdDP(ClientId client, std::optional<bool> showNotices)
	{
		if (!HasPenalty())
		{
			PrintUserCmdText(client, L"There is no death penalty on this server.");
			return;
		}

		if (showNotices)
		{
			global->clients[client].showPenaltyOnLaunch = *showNotices;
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
	    PlayerCommand(L"/dp", L"[on/off]", UserCmdDP, L"Shows the credits you would be charged if you died, or turns the notices about them on or off."),
	};
} // namespace Plugins::DeathPenalty

using namespace Plugins::DeathPenalty;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Death Penalty");
	info->SetShortName("death_penalty");
	info->SetDescription("Players lose credits when they die, depending on what their ship is worth. Their killer can get a part of it.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	info->AddHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	info->AddHook(HookedCall::FLHook__LoadCharacterSettings, &LoadUserCharSettings, HookStep::After);
	info->AddHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
}
