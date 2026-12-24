/**
 * @date Unknown
 * @author ||KOS||Acid (Ported by Raikkonen)
 * @defgroup KillTracker Kill Tracker
 * @brief
 * This plugin is used to count pvp kills and save them in the player file. Vanilla doesn't do this by default.
 * Also keeps track of damage taken between players, prints greatest damage contributor.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - kills [charname] - Shows the pvp kills of this player, or if there is no name, of the player who typed it.
 *
 * @paragraph adminCmds Admin Commands
 * There are no admin commands in this plugin.
 *
 * @paragraph configuration Configuration
 * No configuration file is needed.
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 *
 * @paragraph optional Optional Plugin Dependencies
 * This plugin has no dependencies.
 */

#include "KillTracker.h"

IMPORT uint g_DmgTo;

namespace Plugins::KillTracker
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup KillTracker
	 * @brief Prints number of NPC kills for each arch
	 */
	void PrintNPCKills(uint client, std::wstring& charFile, int& numKills)
	{
		for (const auto lines = Hk::Player::ReadCharFile(charFile); auto& str : lines.value())
		{
			if (std::wstring lineName = Trim(GetParam(str, '=', 0)); lineName == L"ship_type_killed")
			{
				uint shipArchId = ToUInt(GetParam(str, '=', 1));
				int count = ToInt(GetParam(str, ',', 1));
				numKills += count;
				const Archetype::Ship* ship = Archetype::GetShip(shipArchId);
				if (!ship)
					continue;
				PrintUserCmdText(client, std::format(L"NPC kills:  {} {}", Hk::Message::GetWStringFromIdS(ship->iIdsName), count));
			}
		}
		PrintUserCmdText(client, std::format(L"Total kills: {}", numKills));
	}

	/** @ingroup KillTracker
	 * @brief Called when a player types "/kills".
	 */
	void UserCmd_Kills(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		ClientId clientId = player ? player->client : client;

		int numKills = Hk::Player::GetPvpKills(clientId).value();
		PrintUserCmdText(client, std::format(L"PvP kills: {}", numKills));
		if (global->config->enableNPCKillOutput)
		{
			std::wstring printCharname = Hk::Client::GetCharacterNameByID(clientId).value();
			PrintNPCKills(client, printCharname, numKills);
		}
		int rank = Hk::Player::GetRank(clientId).value();
		PrintUserCmdText(client, std::format(L"Level: {}", rank));
	}

	/** @ingroup KillTracker
	 * @brief Keeps track of the kills of the player during their current session
	 */
	void TrackKillStreaks(ClientId& clientVictim, ClientId& clientKiller = NULL)
	{
		if (clientKiller != NULL)
		{
			if (auto killerKillStreak = global->killStreaks.find(clientKiller); killerKillStreak != global->killStreaks.end())
			{
				global->killStreaks[clientKiller]++;
			}
			else if (killerKillStreak == global->killStreaks.end())
			{
				global->killStreaks[clientKiller] = 1;
			};
		}

		if (auto victimKillStreak = global->killStreaks.find(clientVictim); victimKillStreak != global->killStreaks.end())
		{
			global->killStreaks[clientVictim] = 0;
		}
	}

	/** @ingroup KillTracker
	 * @brief Hook on ShipDestroyed. Increments the number of kills of a player if there is one.
	 */
	void ShipDestroyed(DamageList** _dmg, const DWORD** ecx, const uint& kill)
	{
		if (kill == 1)
		{
			const CShip* cShip = Hk::Player::CShipFromShipDestroyed(ecx);

			if (ClientId client = cShip->GetOwnerPlayer())
			{
				const DamageList* dmg = *_dmg;
				const auto killerId = Hk::Client::GetClientIdByShip(
				    dmg->get_cause() == DamageCause::Unknown ? ClientInfo[client].dmgLast.get_inflictor_id() : dmg->get_inflictor_id());
				const auto victimId = Hk::Client::GetClientIdByShip(cShip->get_id());

				if (victimId.has_error())
					return;

				if (killerId.has_error()) // The player was not killed by another player
				{
					TrackKillStreaks(*victimId);
				}
				else if (killerId.value() != client)
				{
					Hk::Player::IncrementPvpKills(killerId.value());
					TrackKillStreaks(*victimId, *killerId);
				}
			}
		}
	}

	/** @ingroup KillTracker
	 * @brief Hook on damage entry
	 */
	void AddDamageEntry(
	    const DamageList** damageList, const ushort& subObjId, const float& newHitPoints, [[maybe_unused]] const enum DamageEntry::SubObjFate& fate)
	{
		if (global->config->enableDamageTracking && g_DmgTo && subObjId == 1)
		{
			if (const auto& inflictor = (*damageList)->inflictorPlayerId; inflictor && g_DmgTo && inflictor != g_DmgTo)
			{
				float hpLost = global->lastPlayerHealth[g_DmgTo] - newHitPoints;
				global->damageArray[inflictor][g_DmgTo] += hpLost;
			}
			global->lastPlayerHealth[g_DmgTo] = newHitPoints;
		}
	}

	/** @ingroup KillTracker
	 * @brief Clears the damage taken for a given ClientId
	 */
	void clearDamageTaken(ClientId& victim)
	{
		for (auto& damageDealt : global->damageArray)
			damageDealt[victim] = 0.0f;
	}

	/** @ingroup KillTracker
	 * @brief Clears the damage done for a given ClientId
	 */
	void clearDamageDone(ClientId& inflictor)
	{
		global->damageArray[inflictor].fill(0.0f);
	}

	/** @ingroup KillTracker
	 * @brief Hook on SendDeathMessage, prints out the various messages this plugin is responsible for sending
	 */
	void SendDeathMessage([[maybe_unused]] const std::wstring& message, const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		const auto victim = Hk::Client::GetCharacterNameByID(clientVictim);
		const auto killer = Hk::Client::GetCharacterNameByID(clientKiller);

		if (global->config->enableDamageTracking && clientVictim && clientKiller)
		{
			uint greatestInflictorId = 0;
			float greatestDamageDealt = 0.0f;
			float totalDamageTaken = 0.0f;
			for (uint inflictorIndex = 1; inflictorIndex < global->damageArray[0].size(); inflictorIndex++)
			{
				float damageDealt = global->damageArray[inflictorIndex][clientVictim];
				totalDamageTaken += damageDealt;
				if (damageDealt > greatestDamageDealt)
				{
					greatestDamageDealt = damageDealt;
					greatestInflictorId = inflictorIndex;
				}
			}
			clearDamageTaken(clientVictim);
			// They may have left since then
			if (const auto inflictor = Hk::Client::GetCharacterNameByID(greatestInflictorId); inflictor.has_value() && victim.has_value())
			{
				std::wstring victimName = victim.value();
				std::wstring greatestInflictorName = inflictor.value();
				auto damage = static_cast<uint>(ceil((greatestDamageDealt / totalDamageTaken) * 100));
				std::wstring greatestDamageMessage =
				    std::vformat(global->config->deathDamageTemplate, std::make_wformat_args(victimName, greatestInflictorName, damage));

				greatestDamageMessage = Hk::Message::FormatMsg(MessageColor::Orange, MessageFormat::Normal, greatestDamageMessage);
				Hk::Message::FMsgS(system, greatestDamageMessage);
			}
		}

		if (clientKiller == clientVictim) // Self-destruction does not count as a kill
			return;

		// Messages relating to kill streaks
		if (!global->killStreakTemplates.empty() && victim.has_value() && killer.has_value())
		{
			std::wstring killerName = killer.value();
			std::wstring victimName = victim.value();
			uint numKills = global->killStreaks[clientKiller];

			const auto templateMessage = global->killStreakTemplates.find(numKills);
			if (templateMessage != global->killStreakTemplates.end())
			{
				std::wstring killStreakMessage = std::vformat(templateMessage->second, std::make_wformat_args(killerName, victimName, numKills));
				killStreakMessage = Hk::Message::FormatMsg(MessageColor::Orange, MessageFormat::Normal, killStreakMessage);
				Hk::Message::FMsgS(system, killStreakMessage);
			}
		}

		// Messages relating to milestones
		if (const auto kills = Hk::Player::GetPvpKills(clientKiller); !global->milestoneTemplates.empty() && killer.has_value() && kills.has_value())
		{
			std::wstring killerName = killer.value();
			auto numServerKills = kills.value();

			auto templateMessage = global->milestoneTemplates.find(numServerKills);
			if (templateMessage != global->milestoneTemplates.end())
			{
				std::wstring milestoneMessage = std::vformat(templateMessage->second, std::make_wformat_args(killerName, numServerKills));
				milestoneMessage = Hk::Message::FormatMsg(MessageColor::Orange, MessageFormat::Normal, milestoneMessage);
				Hk::Message::FMsgS(system, milestoneMessage);
			}
		}
	}

	/** @ingroup KillTracker
	 * @brief Disconnect hook. Clears all the info we are tracking
	 */
	void Disconnect(ClientId& client, [[maybe_unused]] EFLConnection conn)
	{
		if (global->config->enableDamageTracking)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
		}
		if (!global->killStreakTemplates.empty())
		{
			auto clientStreakEntry = global->killStreaks.find(client);
			if (clientStreakEntry != global->killStreaks.end())
			{
				global->killStreaks.erase(clientStreakEntry);
			}
		}
	}

	/** @ingroup KillTracker
	 * @brief PlayerLaunch hook. Clears damage tracking
	 */
	void PlayerLaunch([[maybe_unused]] ShipId shipId, ClientId& client)
	{
		if (global->config->enableDamageTracking)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
			if (const auto shipArchId = Hk::Player::GetShipID(client); shipArchId.has_value())
				global->lastPlayerHealth[client] = Archetype::GetShip(shipArchId.value())->fHitPoints * Players[client].fRelativeHealth;
		}
	}

	/** @ingroup KillTracker
	 * @brief CharacterSelect hook. Clears damage tracking
	 */
	void CharacterSelect([[maybe_unused]] CHARACTER_ID const& cid, ClientId& client)
	{
		if (global->config->enableDamageTracking)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
		}
	}

	const std::vector commands = {
	    PlayerCommand(L"/kills", L"[charname]", UserCmd_Kills, L"Displays how many pvp kills you (or player you named) have."),
	};

	/** @ingroup KillTracker
	 * @brief LoadSettings hook. Loads/generates config file and sets up global variables
	 */
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->config = std::make_unique<Config>(config);
		for (auto& subArray : global->damageArray)
			subArray.fill(0.0f);
		for (auto const& killStreakTemplate : global->config->killStreakTemplates)
		{
			global->killStreakTemplates[killStreakTemplate.number] = killStreakTemplate.message;
		}
		for (auto const& milestoneTemplate : global->config->milestoneTemplates)
		{
			global->milestoneTemplates[milestoneTemplate.number] = milestoneTemplate.message;
		}
	}
} // namespace Plugins::KillTracker

using namespace Plugins::KillTracker;

REFL_AUTO(type(KillMessage), field(number, AttrHelp("The number of kills.")), field(message, AttrHelp("The message.")));
REFL_AUTO(type(Config), field(enableNPCKillOutput, AttrHelp("Lets players see how many NPCs of each ship they have killed.")),
    field(deathDamageTemplate,
        AttrHelp("The message about who did the most damage. {0} is the victim, {1} the player who did the most damage, and {2} the percentage.")),
    field(enableDamageTracking, AttrHelp("Tells everyone in the system who did the most damage when a player is killed.")),
    field(killStreakTemplates, AttrHelp("Messages for kills in a row. {0} is the killer, {1} the victim, and {2} the number of kills.")),
    field(milestoneTemplates, AttrHelp("Messages for all kills of a player. {0} is the player.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Kill Tracker");
	pi->shortName("kill_tracker");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returncode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IEngine__AddDamageEntry, &AddDamageEntry, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMessage);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &Disconnect);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect);
}
