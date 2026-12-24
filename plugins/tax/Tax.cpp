/**
 * @date July, 2022
 * @author Nekura Mew
 * @defgroup Tax Tax
 * @brief
 * The Tax plugin allows players to issue 'formally' make credit demands and declare hostilities.
 *
 * @paragraph cmds Player Commands
 * -tax <amount> - demand listed amount from the player, for amount equal zero, it declares hostilities.
 * -pay - submits the demanded payment to the issuing player
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "Tax.h"

namespace Plugins::Tax
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();
	// Functions
	void RemoveTax(const Tax& toRemove)
	{
		auto taxToRemove = std::ranges::find_if(
		    global->lsttax, [&toRemove](const Tax& tax) { return tax.targetId == toRemove.targetId && tax.initiatorId == toRemove.initiatorId; });
		global->lsttax.erase(taxToRemove);
	}

	void UserCmdTax(ClientId client, Credits amount)
	{
		const auto& noPvpSystems = FLHookConfig::c()->general.noPVPSystemsHashed;
		// no-pvp check
		if (SystemId system = Hk::Player::GetSystem(client).value(); std::ranges::find(noPvpSystems, system) != noPvpSystems.end())
		{
			PrintUserCmdText(client, L"You can't demand a tax in this system, because players can't fight here.");
			return;
		}

		const uint taxValue = amount;

		if (taxValue > global->config->maximumTax)
		{
			PrintUserCmdText(client, std::format(L"The tax can be up to {} credits.", ToMoneyStr(global->config->maximumTax)));
			return;
		}

		const auto characterName = Hk::Client::GetCharacterNameByID(client);

		const auto clientTargetObject = Hk::Player::GetTargetClientID(client);

		if (clientTargetObject.has_error())
		{
			PrintUserCmdText(client, L"You have not targeted a player.");
			return;
		}

		const auto clientTarget = clientTargetObject.value();
		const auto secs = Hk::Player::GetOnlineTime(clientTarget);
		const auto targetCharacterName = Hk::Client::GetCharacterNameByID(clientTarget);
		if (secs.has_error() || secs.value() < static_cast<int>(global->config->minimumPlayTime * 60))
		{
			PrintUserCmdText(client, L"This player is too new to pay a tax.");
			return;
		}

		for (const auto& [targetId, initiatorId, target, initiator, cash, f1] : global->lsttax)
		{
			if (targetId == clientTarget)
			{
				PrintUserCmdText(client, L"Somebody already demands a tax from this player.");
				return;
			}
		}

		Tax tax;
		tax.initiatorId = client;
		tax.targetId = clientTarget;
		tax.target = targetCharacterName.value();
		tax.cash = taxValue;
		global->lsttax.push_back(tax);

		const auto& config = *global->config;
		auto message = ReplaceStr(taxValue ? config.demandMessage : config.huntingMessage, L"%player", characterName.value());
		message = ReplaceStr(message, L"%amount", std::to_wstring(taxValue));
		Hk::Message::FMsg(clientTarget, config.messageStyle.Apply(message));

		// send confirmation msg
		if (taxValue > 0)
			PrintUserCmdText(client, std::format(L"You demand a tax of {} credits from {}.", ToMoneyStr(taxValue), targetCharacterName.value()));
		else
			PrintUserCmdText(client, ReplaceStr(config.huntingConfirmation, L"%player", targetCharacterName.value()));
	}

	void UserCmdPay(ClientId client)
	{
		for (auto& it : global->lsttax)
			if (it.targetId == client)
			{
				if (it.cash == 0)
				{
					PrintUserCmdText(client, global->config->cannotPayMessage);
					return;
				}

				if (const auto cash = Hk::Player::GetCash(client); cash.has_error() || cash.value() < it.cash)
				{
					PrintUserCmdText(client, L"You don't have enough credits to pay the tax.");
					PrintUserCmdText(it.initiatorId, L"The player does not have enough credits to pay the tax.");
					return;
				}
				Hk::Player::RemoveCash(client, it.cash);
				PrintUserCmdText(client, L"You paid the tax.");
				Hk::Player::AddCash(it.initiatorId, it.cash);
				const auto characterName = Hk::Client::GetCharacterNameByID(client);
				PrintUserCmdText(it.initiatorId, std::format(L"{} paid the tax!", characterName.value()));
				const uint initiatorId = it.initiatorId;
				RemoveTax(it);
				Hk::Player::SaveChar(client);
				Hk::Player::SaveChar(initiatorId);
				return;
			}

		PrintUserCmdText(client, L"Nobody demands a tax from you.");
	}

	/** @ingroup Tax
	 * @brief Ends the tax of a player who leaves without having paid, and kills them if they are in space.
	 */
	void AbortTax(ClientId client)
	{
		const auto tax = std::ranges::find(global->lsttax, client, &Tax::targetId);
		if (tax == global->lsttax.end())
			return;

		if (const auto ship = Hk::Player::GetShip(client); ship.has_value() && global->config->killDisconnectingPlayers)
		{
			pub::SpaceObj::SetRelativeHealth(ship.value(), 0.0f);
		}

		PrintUserCmdText(tax->initiatorId, std::format(L"{} left without paying the tax.", tax->target));
		global->lsttax.erase(tax);
	}

	// Hooks

	/** @ingroup Tax
	 * @brief Hook on TimerNPCAndF1Check. Once their F1 time is over, FLHook lets players leave right after this.
	 */
	void F1Check()
	{
		const auto now = Hk::Time::GetUnixMiliseconds();
		for (auto tax = global->lsttax.begin(); tax != global->lsttax.end();)
		{
			const ClientId client = (tax++)->targetId;
			if (ClientInfo[client].tmF1Time && now >= ClientInfo[client].tmF1Time)
				AbortTax(client);
		}
	}

	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		AbortTax(client);

		// The next player to join can get the same client id, and must not end up with this tax.
		global->lsttax.remove_if([&client](const Tax& tax) { return tax.initiatorId == client; });
	}

	// Load Settings
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);
	}

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/tax", L"<amount>", UserCmdTax, L"Demand listed amount from your current target. An amount of 0 declares hostilities."),
	    PlayerCommand(L"/pay", L"", UserCmdPay, L"Pays a tax request that has been issued to you."),
	};

} // namespace Plugins::Tax

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
using namespace Plugins::Tax;

REFL_AUTO(type(Config), field(maximumTax, AttrHelp("The most that a player can demand, in credits.")),
    field(minimumPlayTime, AttrHelp("Characters that were played for less than this can't be taxed, in minutes. For example 60, to protect new players.")),
    field(demandMessage, AttrNotEmpty<std::wstring> {}, AttrHelp("What the victim is told about the demand. %player and %amount are replaced.")),
    field(huntingMessage, AttrNotEmpty<std::wstring> {}, AttrHelp("What the victim is told if the attacker demands nothing. %player is replaced.")),
    field(huntingConfirmation, AttrNotEmpty<std::wstring> {}, AttrHelp("What the attacker is told in this case. %player is replaced.")),
    field(cannotPayMessage, AttrNotEmpty<std::wstring> {}, AttrHelp("What the victim is told after /pay in this case.")),
    field(messageStyle, AttrHelp("What the messages to the victim look like.")),
    field(killDisconnectingPlayers, AttrHelp("Kills players who disconnect in space instead of paying.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Tax");
	pi->shortName("tax");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::FLHook__TimerNPCAndF1Check, &F1Check);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
}
