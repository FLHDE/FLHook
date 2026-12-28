#include "Tax.hpp"

namespace Plugins::Tax
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Removes a tax from the list.
	 * @param toRemove The tax.
	 */
	void RemoveTax(const Tax& toRemove)
	{
		auto taxToRemove = std::ranges::find_if(
		    global->taxes, [&toRemove](const Tax& tax) { return tax.targetId == toRemove.targetId && tax.initiatorId == toRemove.initiatorId; });
		global->taxes.erase(taxToRemove);
	}

	/**
	 * @brief The command /tax: demands credits from the player who is targeted.
	 * @param client The player.
	 * @param amount The number of credits.
	 */
	void UserCmdTax(ClientId client, Credits amount)
	{
		const auto& noPvpSystems = FLHookConfig::GetConst()->general.noPVPSystemsHashed;
		const auto system = Hk::Player::GetSystem(client);
		if (HasFailed(client, system))
			return;

		if (std::ranges::find(noPvpSystems, system.value()) != noPvpSystems.end())
		{
			PrintUserCmdText(client, L"You can't demand a tax in this system, because players can't fight here.");
			return;
		}

		const uint taxValue = amount;

		if (taxValue > global->config.maximumTax)
		{
			PrintUserCmdText(client, std::format(L"The tax can be up to {} credits.", ToMoneyStr(global->config.maximumTax)));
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
		const auto seconds = Hk::Player::GetOnlineTime(clientTarget);
		const auto targetCharacterName = Hk::Client::GetCharacterNameByID(clientTarget);
		if (HasFailed(client, targetCharacterName))
			return;

		if (seconds.has_error() || seconds.value() < static_cast<int>(global->config.minimumPlayTime * 60))
		{
			PrintUserCmdText(client, L"This player is too new to pay a tax.");
			return;
		}

		if (std::ranges::find(global->taxes, clientTarget, &Tax::targetId) != global->taxes.end())
		{
			PrintUserCmdText(client, L"Somebody already demands a tax from this player.");
			return;
		}

		Tax tax;
		tax.initiatorId = client;
		tax.targetId = clientTarget;
		tax.target = targetCharacterName.value();
		tax.cash = taxValue;
		global->taxes.push_back(tax);

		const auto& config = global->config;
		auto message = ReplaceStr(taxValue ? config.demandMessage : config.huntingMessage, L"%player", characterName.value_or(L""));
		message = ReplaceStr(message, L"%amount", std::to_wstring(taxValue));
		Hk::Message::FMsg(clientTarget, config.messageStyle.Apply(message));

		if (taxValue > 0)
			PrintUserCmdText(client, std::format(L"You demand a tax of {} credits from {}.", ToMoneyStr(taxValue), targetCharacterName.value()));
		else
			PrintUserCmdText(client, ReplaceStr(config.huntingConfirmation, L"%player", targetCharacterName.value()));
	}

	/**
	 * @brief The command /pay: pays what somebody has demanded.
	 * @param client The player.
	 */
	void UserCmdPay(ClientId client)
	{
		for (const auto& it : global->taxes)
			if (it.targetId == client)
			{
				if (it.cash == 0)
				{
					PrintUserCmdText(client, global->config.cannotPayMessage);
					return;
				}

				if (!Hk::Player::CanPay(client, it.cash))
				{
					PrintUserCmdText(it.initiatorId, L"The player does not have enough credits to pay the tax.");
					return;
				}

				if (const auto payment = Hk::Player::GiveCash(client, it.initiatorId, it.cash); payment.has_error())
				{
					PrintUserCmdText(client, std::format(L"{} You still have your credits.", Hk::Err::ErrGetText(payment.error())));
					return;
				}

				PrintUserCmdText(client, L"You paid the tax.");
				PrintUserCmdText(it.initiatorId, std::format(L"{} paid the tax!", Hk::Client::GetCharacterNameByID(client).value_or(L"")));
				RemoveTax(it);
				return;
			}

		PrintUserCmdText(client, L"Nobody demands a tax from you.");
	}

	/**
	 * @brief Ends the tax of a player who leaves without having paid, and kills them if they are in space.
	 * @param client The player.
	 */
	void AbortTax(ClientId client)
	{
		const auto tax = std::ranges::find(global->taxes, client, &Tax::targetId);
		if (tax == global->taxes.end())
			return;

		if (const auto ship = Hk::Player::GetShip(client); ship.has_value() && global->config.killDisconnectingPlayers)
		{
			pub::SpaceObj::SetRelativeHealth(ship.value(), 0.0f);
		}

		PrintUserCmdText(tax->initiatorId, std::format(L"{} left without paying the tax.", tax->target));
		global->taxes.erase(tax);
	}

	/** @brief Ends the taxes of those who go to the character menu. Once their time for that is over, FLHook lets them leave right after this. */
	void F1Check()
	{
		const auto now = Hk::Time::GetUnixMiliseconds();
		for (auto tax = global->taxes.begin(); tax != global->taxes.end();)
		{
			const ClientId client = (tax++)->targetId;
			if (ClientInfo[client].f1Time && now >= ClientInfo[client].f1Time)
				AbortTax(client);
		}
	}

	/**
	 * @brief Called when a player leaves the server.
	 * @param client The player.
	 * @param state How the connection has ended.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		AbortTax(client);

		// The next player to join can get the same client id, and must not end up with this tax.
		global->taxes.remove_if([&client](const Tax& tax) { return tax.initiatorId == client; });
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}

	const std::vector commands = {
	    PlayerCommand(L"/tax", L"<amount>", UserCmdTax, L"Demand listed amount from your current target. An amount of 0 declares hostilities."),
	    PlayerCommand(L"/pay", L"", UserCmdPay, L"Pays a tax request that has been issued to you."),
	};

} // namespace Plugins::Tax

using namespace Plugins::Tax;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Tax");
	info->SetShortName("tax");
	info->SetDescription("Players can demand credits from others, who can pay or refuse.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(FLHook__TimerNPCAndF1Check, &F1Check);
	info->AddHook(IServerImpl__DisConnect, &DisConnect);
}
