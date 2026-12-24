/**
 * @date Unknown
 * @author ||KOS||Acid (Ported by Raikkonen 2022)
 * @defgroup BountyHunt Bounty Hunt
 * @brief
 * The "Bounty Hunt" plugin allows players to put bounties on each other that can be collected by destroying that player.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - bounties - Lists the bounties that can be earned.
 * - bountyhunt <player> <amount> [timelimit] - Places a bounty on the specified player. When another player kills them, they gain <credits>.
 * - bountyhuntid <id> <amount> [timelimit] - Same as above but with an id instead of a player name. Use /ids
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "enableBountyHunt": true,
 *     "levelProtect": 0,
 *     "minimalHuntTime": 1,
 *     "maximumHuntTime": 240,
 *     "defaultHuntTime": 30
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * None
 */

#include "BountyHunt.h"

namespace Plugins::BountyHunt
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup BountyHunt
	 * @brief Pays the credits of a bounty to a character. If this fails, the bounty has to stay, so that the credits aren't lost.
	 */
	bool PayBounty(const BountyHunt& bounty, const std::wstring& character)
	{
		const auto cashError = Hk::Player::AddCash(character, bounty.cash);
		if (cashError.has_error())
		{
			Console::ConWarn(
			    std::format("Unable to pay a bounty of {} credits to {}: {}", bounty.cash, wstos(character), wstos(Hk::Err::ErrGetText(cashError.error()))));
			return false;
		}
		return true;
	}

	//! Tells the player if they cannot use the commands of this plugin.
	bool IsEnabled(ClientId client)
	{
		if (!global->config->enableBountyHunt)
			PrintUserCmdText(client, L"Command disabled");
		return global->config->enableBountyHunt;
	}

	/** @ingroup BountyHunt
	 * @brief User Command for /bounties. Print all the active bounty hunts to the player
	 */
	void UserCmdBounties(ClientId client)
	{
		if (!IsEnabled(client))
			return;

		PrintUserCmdText(client, global->bountyHunt.empty() ? L"There are no bounty hunts at the moment." : L"Offered Bounty Hunts:");
		for (auto const& [targetId, target, initiator, cash, end] : global->bountyHunt)
		{
			PrintUserCmdText(client,
			    std::format(L"Kill {} and earn {} credits ({} minutes left)", target, cash, (end - std::min(end, Hk::Time::GetUnixMiliseconds())) / 60000));
		}
	}

	/** @ingroup BountyHunt
	 * @brief User Command for /bountyhunt. Creates a bounty against a specified player.
	 */
	void UserCmdBountyHunt(ClientId client, const OnlinePlayer& target, Credits prize, std::optional<uint> minutes)
	{
		if (!IsEnabled(client))
			return;

		if (prize == 0)
		{
			PrintUserCmdText(client, L"The bounty has to be more than 0 credits.");
			return;
		}

		if (Hk::Player::GetRank(target.client).value() < global->config->levelProtect)
		{
			PrintUserCmdText(client, L"Low level players may not be hunted.");
			return;
		}

		// clamp the hunting time to configured range, or set default if not specified
		uint time = minutes.value_or(0);
		if (time)
		{
			time = std::min(global->config->maximumHuntTime, std::max(global->config->minimalHuntTime, time));
		}
		else
		{
			time = global->config->defaultHuntTime;
		}

		if (uint clientCash = Hk::Player::GetCash(client).value(); clientCash < prize)
		{
			PrintUserCmdText(client, L"You do not possess enough credits.");
			return;
		}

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

	/** @ingroup BountyHunt
	 * @brief User Command for /bountyhuntid. Creates a bounty against a specified player.
	 */
	void UserCmdBountyHuntID(ClientId client, const OnlinePlayerById& target, Credits prize, std::optional<uint> minutes)
	{
		UserCmdBountyHunt(client, target, prize, minutes);
	}

	/** @ingroup BountyHunt
	 * @brief Checks for expired bounties.
	 */
	void BhTimeOutCheck()
	{
		std::erase_if(global->bountyHunt, [now = Hk::Time::GetUnixMiliseconds()](const BountyHunt& bounty) {
			if (bounty.end >= now || !PayBounty(bounty, bounty.target))
				return false;

			Hk::Message::MsgU(bounty.target + L" was not hunted down and earned " + std::to_wstring(bounty.cash) + L" credits.");
			return true;
		});
	}

	/** @ingroup BountyHunt
	 * @brief Processes a ship death to see if it was part of a bounty.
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

	// Timer Hook
	const std::vector<Timer> timers = {{BhTimeOutCheck, 60}};

	/** @ingroup BountyHunt
	 * @brief Hook for SendDeathMsg to call BillCheck
	 */
	void SendDeathMsg([[maybe_unused]] const std::wstring& msg, [[maybe_unused]] const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		if (global->config->enableBountyHunt)
		{
			BillCheck(clientVictim, clientKiller);
		}
	}

	void checkIfPlayerFled(ClientId client)
	{
		std::erase_if(global->bountyHunt, [client](const BountyHunt& bounty) {
			if (bounty.targetId != client || !PayBounty(bounty, bounty.initiator))
				return false;

			Hk::Message::MsgU(L"The coward " + bounty.target + L" has fled. " + bounty.initiator + L" has been refunded.");
			return true;
		});
	}

	/** @ingroup BountyHunt
	 * @brief Hook for Disconnect to see if the player had a bounty on them
	 */
	void DisConnect(ClientId& client, [[maybe_unused]] const enum EFLConnection& state)
	{
		checkIfPlayerFled(client);
	}

	/** @ingroup BountyHunt
	 * @brief Hook for CharacterSelect to see if the player had a bounty on them
	 */
	void CharacterSelect([[maybe_unused]] const std::string& charFilename, ClientId& client)
	{
		checkIfPlayerFled(client);
	}

	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/bounties", L"", UserCmdBounties, L"Lists the bounties that you can earn."),
	    PlayerCommand(L"/bountyhunt", L"<charname> <credits> [minutes]", UserCmdBountyHunt,
	        L"Places a bounty on the specified player. When another player kills them, they gain <credits>."),
	    PlayerCommand(
	        L"/bountyhuntid", L"<id> <credits> [minutes]", UserCmdBountyHuntID, L"Same as /bountyhunt but with an id instead of a player name. Use /ids"),
	};

	// Load Settings
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);
	}
} // namespace Plugins::BountyHunt

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////
using namespace Plugins::BountyHunt;

REFL_AUTO(type(Config), field(enableBountyHunt, AttrHelp("Whether players can put a bounty on other players.")),
    field(levelProtect, AttrHelp("Players below this level can't be hunted.")),
    field(minimalHuntTime, AttrHelp("The shortest time that a hunt can take, in minutes.")),
    field(maximumHuntTime, AttrHelp("The longest time that a hunt can take, in minutes.")),
    field(defaultHuntTime, AttrHelp("How long a hunt takes if the player doesn't say it, in minutes.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Bounty Hunt");
	pi->shortName("bounty_hunt");
	pi->mayUnload(false);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->timers(&timers);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMsg);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &DisConnect);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect, HookStep::After);
}
