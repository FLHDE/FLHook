#include "BountyHunt.h"

namespace Plugins::BountyHunt
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Pays the credits of a bounty to a character. If this fails, the bounty has to stay, so that the credits aren't lost.
	 * @param bounty The bounty.
	 * @param character The name of the character.
	 * @return False if it did not work.
	 */
	bool PayBounty(const BountyHunt& bounty, const std::wstring& character)
	{
		const auto payment = Hk::Player::AddCash(character, bounty.cash);
		if (payment.has_value() || payment.error() == Error::CharacterDoesNotExist) // nobody misses the credits if the character was deleted
			return true;

		Console::ConWarn(
		    std::format("Unable to pay a bounty of {} credits to {}: {}", bounty.cash, wstos(character), wstos(Hk::Err::ErrGetText(payment.error()))));
		return false;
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

		if (Hk::Player::GetRank(target.client).value() < global->config.minimumLevel)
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
		for (const auto& bh : global->bountyHunt)
		{
			if (bh.initiator == initiator && bh.targetId == target.client)
			{
				PrintUserCmdText(client, L"You already have a bounty on this player.");
				return;
			}
		}

		Hk::Player::RemoveCash(client, prize);

		BountyHunt bh;
		bh.end = Hk::Time::GetUnixMiliseconds() + (static_cast<mstime>(time) * 60000);
		bh.initiator = initiator;
		bh.cash = prize;
		bh.target = target.name;
		bh.targetId = target.client;

		global->bountyHunt.push_back(bh);

		Hk::Message::MsgU(
		    bh.initiator + L" offers " + std::to_wstring(bh.cash) + L" credits for killing " + bh.target + L" in " + std::to_wstring(time) + L" minutes.");
	}

	/** @brief Ends the bounties whose time is over. The credits go to the player who should have been killed. */
	void BhTimeOutCheck()
	{
		std::erase_if(global->bountyHunt, [now = Hk::Time::GetUnixMiliseconds()](const BountyHunt& bounty) {
			if (bounty.end >= now || !PayBounty(bounty, bounty.target))
				return false;

			Hk::Message::MsgU(bounty.target + L" was not hunted down and earned " + std::to_wstring(bounty.cash) + L" credits.");
			return true;
		});
	}

	/**
	 * @brief Pays the bounty for a player who has died.
	 * @param client The player who has died.
	 * @param killer The player who has killed them, or 0.
	 */
	void BillCheck(ClientId client, ClientId killer)
	{
		std::erase_if(global->bountyHunt, [client, killer](const BountyHunt& bounty) {
			if (bounty.targetId != client)
				return false;

			if (killer == 0 || client == killer)
			{
				Hk::Message::MsgU(L"The hunt for " + bounty.target + L" still goes on.");
				return false;
			}

			const auto* winner = ToWChar(Players.GetActiveCharacterName(killer));
			if (!winner)
				return PayBounty(bounty, bounty.initiator);

			if (!PayBounty(bounty, winner))
				return false;

			Hk::Message::MsgU(winner + (L" has killed " + bounty.target) + L" and earned " + std::to_wstring(bounty.cash) + L" credits.");
			return true;
		});
	}

	const std::vector<Timer> timers = {{BhTimeOutCheck, 60}};

	/**
	 * @brief Called when a player has died.
	 * @param msg The message.
	 * @param system The system.
	 * @param clientVictim The player who has died.
	 * @param clientKiller The player who has killed them, if there is one.
	 */
	void SendDeathMsg([[maybe_unused]] const std::wstring& msg, [[maybe_unused]] const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		BillCheck(clientVictim, clientKiller);
	}

	/**
	 * @brief Ends the bounties for a player who leaves. The credits go back to the player who has paid them.
	 * @param client The player.
	 */
	void checkIfPlayerFled(ClientId client)
	{
		std::erase_if(global->bountyHunt, [client](const BountyHunt& bounty) {
			if (bounty.targetId != client || !PayBounty(bounty, bounty.initiator))
				return false;

			Hk::Message::MsgU(L"The coward " + bounty.target + L" has fled. " + bounty.initiator + L" has been refunded.");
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
		checkIfPlayerFled(client);
	}

	/**
	 * @brief Called when a player selects a character.
	 * @param charFilename The character file.
	 * @param client The player.
	 */
	void CharacterSelect([[maybe_unused]] const std::string& charFilename, ClientId& client)
	{
		checkIfPlayerFled(client);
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

REFL_AUTO(type(Config), field(minimumLevel, AttrHelp("Players below this level can't be hunted. 0 switches it off.")),
    field(huntTime, AttrHelp("The shortest and the longest time that players can choose for a hunt, in minutes.")),
    field(defaultHuntTime, AttrHelp("How long a hunt takes if the player doesn't choose it, in minutes.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Bounty Hunt");
	pi->shortName("bounty_hunt");
	pi->description("Players can offer credits for killing another player. Whoever does it in time gets them.");
	pi->mayUnload(false);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMsg);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect, HookStep::After);
}
