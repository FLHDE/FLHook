#include "BountyHunt.hpp"

namespace Plugins::BountyHunt
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Pays the credits of a hunt that is over, and tells everyone about it.
	 * @param payment Who gets how much.
	 * @return An error if it did not work.
	 */
	static cpp::result<void, Error> Pay(const Payment& payment)
	{
		const auto result = Hk::Player::AddCash(payment.character, payment.cash);
		if (result.has_error() && result.error() != Error::CharacterDoesNotExist) // nobody misses the credits if the character was deleted
			return result;

		Hk::Message::MsgU(payment.message);
		return {};
	}

	/**
	 * @brief Pays the credits of a hunt that is over. If this fails, the plugin tries it again later, so that the credits aren't lost.
	 * @param bounty The bounty. The caller has to remove it.
	 * @param character The name of the character who gets the credits. Nothing that happens later changes this.
	 * @param message What everyone is told once it is paid.
	 */
	static void EndHunt(const BountyHunt& bounty, const std::wstring& character, const std::wstring& message)
	{
		const Payment payment {character, bounty.cash, message};
		const auto result = Pay(payment);
		if (!result.has_error())
			return;

		Console::ConWarn(std::format("Unable to pay a bounty of {} credits to {}, trying again every minute: {}",
		    bounty.cash,
		    ToNarrow(character),
		    ToNarrow(Hk::Err::ErrGetText(result.error()))));
		global->unpaid.push_back(payment);
	}

	/**
	 * @brief The command /bounty: shows all bounties.
	 * @param client The player.
	 */
	void UserCmdBounties(ClientId client)
	{
		PrintUserCmdText(client, global->bountyHunt.empty() ? L"There are no bounties at the moment." : L"You can earn these bounties:");
		for (auto const& [targetId, target, initiator, cash, end] : global->bountyHunt)
		{
			PrintUserCmdText(client,
			    std::format(L"Kill {} and earn {} credits ({} minutes left)",
			        target,
			        cash,
			        (end - std::min(end, Hk::Time::GetUnixMiliseconds()) + 59999) / 60000)); // rounded up
		}
	}

	/**
	 * @brief The command /bounty place: promises credits to whoever kills a player in time.
	 * @param client The player.
	 * @param target The player who should be killed.
	 * @param prize The number of credits.
	 * @param minutes How long there is time for it.
	 */
	void UserCmdBountyHunt(ClientId client, const OnlinePlayer& target, Credits prize, std::optional<uint> minutes)
	{
		if (prize == 0)
		{
			PrintUserCmdText(client, L"The bounty has to be more than 0 credits.");
			return;
		}

		if (Hk::Player::GetRank(target.client).value_or(0) < global->config.minimumLevel)
		{
			PrintUserCmdText(client, L"The level of this player is too low for a bounty.");
			return;
		}

		const auto& config = global->config;
		const uint time = minutes.value_or(0) ? std::clamp<uint>(*minutes, config.huntTime.minimum, std::max(config.huntTime.minimum, config.huntTime.maximum))
		                                      : config.defaultHuntTime;

		if (!Hk::Player::CanPay(client, prize))
			return;

		const std::wstring initiator = ToWChar(Players.GetActiveCharacterName(client));
		for (const auto& bounty : global->bountyHunt)
		{
			if (bounty.initiator == initiator && bounty.targetId == target.client)
			{
				PrintUserCmdText(client, L"You already have a bounty on this player.");
				return;
			}
		}

		Hk::Player::RemoveCash(client, prize);

		BountyHunt bounty;
		bounty.end = Hk::Time::GetUnixMiliseconds() + (static_cast<mstime>(time) * 60000);
		bounty.initiator = initiator;
		bounty.cash = prize;
		bounty.target = target.name;
		bounty.targetId = target.client;

		global->bountyHunt.push_back(bounty);

		Hk::Message::MsgU(std::format(L"{} offers {} credits for killing {} in {} minutes.", bounty.initiator, bounty.cash, bounty.target, time));
	}

	/** @brief Ends the bounties whose time is over. The credits go to the player who should have been killed. */
	static void EndOldHunts()
	{
		std::erase_if(global->bountyHunt, [now = Hk::Time::GetUnixMiliseconds()](const BountyHunt& bounty) {
			if (bounty.end >= now)
				return false;

			EndHunt(bounty, bounty.target, std::format(L"{} was not hunted down and earned {} credits.", bounty.target, bounty.cash));
			return true;
		});
	}

	/** @brief Pays what could not be paid before, and ends the bounties whose time is over. Is called once per minute. */
	void OnTimer()
	{
		std::erase_if(global->unpaid, [](const Payment& payment) { return !Pay(payment).has_error(); });
		EndOldHunts();
	}

	/**
	 * @brief Pays the bounty for a player who has died.
	 * @param client The player who has died.
	 * @param killer The player who has killed them, or 0.
	 */
	void BillCheck(ClientId client, ClientId killer)
	{
		EndOldHunts(); // the timer may not have seen yet that it is too late
		const std::wstring winner = client == killer ? L"" : Hk::Client::GetCharacterNameByID(killer).value_or(L"");
		std::erase_if(global->bountyHunt, [client, &winner](const BountyHunt& bounty) {
			if (bounty.targetId != client)
				return false;

			if (winner.empty())
			{
				Hk::Message::MsgU(L"The hunt for " + bounty.target + L" still goes on.");
				return false;
			}

			EndHunt(bounty, winner, std::format(L"{} has killed {} and earned {} credits.", winner, bounty.target, bounty.cash));
			return true;
		});
	}

	const std::vector<Timer> timers = {{OnTimer, 60}};

	/**
	 * @brief Called when a player has died.
	 * @param message The message.
	 * @param system The system.
	 * @param clientVictim The player who has died.
	 * @param clientKiller The player who has killed them, if there is one.
	 */
	void SendDeathMsg([[maybe_unused]] const std::wstring& message, [[maybe_unused]] const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		BillCheck(clientVictim, clientKiller);
	}

	/**
	 * @brief Ends the bounties for a player who leaves. The credits go back to the player who has paid them.
	 * @param client The player.
	 */
	void CheckIfPlayerFled(ClientId client)
	{
		EndOldHunts(); // the timer may not have seen yet that they have survived
		std::erase_if(global->bountyHunt, [client](const BountyHunt& bounty) {
			if (bounty.targetId != client)
				return false;

			EndHunt(bounty, bounty.initiator, L"The coward " + bounty.target + L" has fled. " + bounty.initiator + L" has been refunded.");
			return true;
		});
	}

	/**
	 * @brief Called when a player leaves the server.
	 * @param client The player.
	 * @param state How the connection has ended.
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		CheckIfPlayerFled(client);
	}

	/**
	 * @brief Called when a player selects a character. After a death, the hunt goes on.
	 * @param characterFileName The character file.
	 * @param client The player.
	 */
	void CharacterSelect([[maybe_unused]] const std::string& characterFileName, ClientId& client)
	{
		if (!ClientInfo[client].isRespawning)
			CheckIfPlayerFled(client);
	}

	const std::vector commands = {
	    PlayerCommand(L"/bounty", L"", UserCmdBounties, L"Lists the bounties that you can earn."),
	    CannotBeUndone(PlayerCommand(L"/bounty place", L"<player> <credits> [minutes]", UserCmdBountyHunt,
	        L"Places a bounty on a player. Whoever kills them in this time gets the credits.")),
	};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
	}
} // namespace Plugins::BountyHunt

using namespace Plugins::BountyHunt;

DefaultDllMainSettings(LoadSettings);

DescribePlugin("Bounty Hunt", "bounty_hunt", "Players can offer credits for killing another player. Whoever does it in time gets them.");

/**
 * @brief Tells FLHook about the plugin: its settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetMayUnload(false);
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(IEngine__SendDeathMessage, &SendDeathMsg);
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__DisConnect, &DisConnect);
	info->AddHook(IServerImpl__CharacterSelect, &CharacterSelect, After);
}
