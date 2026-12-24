/**
 * @date Unknown
 * @author ||KOS||Acid (Ported by Raikkonen)
 * @defgroup KillTracker Kill Tracker
 * @brief
 * This plugin is used to count pvp kills and save them in the player file. Vanilla doesn't do this by default.
 * Also keeps track of damage taken between players, prints greatest damage contributor, and gives players titles for their kills.
 *
 * @paragraph cmds Player Commands
 * All commands are prefixed with '/' unless explicitly specified.
 * - kills [charname] - Shows the pvp kills and the title of this player, or if there is no name, of the player who typed it.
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
	 * @brief Returns the title with the most kills that the player has reached, or nothing if they have not reached any.
	 */
	static std::wstring GetTitle(uint kills)
	{
		const KillTitle* best = nullptr;
		for (const auto& title : global->config->titles)
		{
			if (title.kills <= kills && (!best || title.kills >= best->kills))
				best = &title;
		}
		return best ? best->title : L"";
	}

	/** @ingroup KillTracker
	 * @brief Called when a player types "/kills".
	 */
	void UserCmd_Kills(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		ClientId clientId = player ? player->client : client;

		int numKills = Hk::Player::GetPvpKills(clientId).value();
		PrintUserCmdText(client, std::format(L"PvP kills: {}", numKills));
		if (const auto title = GetTitle(static_cast<uint>(std::max(numKills, 0))); !title.empty())
			PrintUserCmdText(client, std::format(L"Title: {}", title));
		if (global->config->showNpcKills)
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
		if (global->config->showDamage && g_DmgTo && subObjId == 1)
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

	//! Tells everyone in the system if a player has reached a number of kills for which there is a message.
	static void SendKillMessage(SystemId system, const std::vector<KillMessage>& messages, uint kills, const std::wstring& killer, const std::wstring& victim)
	{
		const auto message = std::ranges::find(messages, kills, &KillMessage::kills);
		if (message == messages.end())
			return;

		auto text = ReplaceStr(message->message, L"%killer", killer);
		text = ReplaceStr(text, L"%victim", victim);
		text = ReplaceStr(text, L"%kills", std::to_wstring(kills));
		Hk::Message::FMsgS(system, global->config->messageStyle.Apply(text));
	}

	/** @ingroup KillTracker
	 * @brief Hook on SendDeathMessage, prints out the various messages this plugin is responsible for sending
	 */
	void SendDeathMessage([[maybe_unused]] const std::wstring& message, const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		const auto victim = Hk::Client::GetCharacterNameByID(clientVictim);
		const auto killer = Hk::Client::GetCharacterNameByID(clientKiller);

		if (global->config->showDamage && clientVictim && clientKiller)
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
				const auto percent = static_cast<uint>(ceil((greatestDamageDealt / totalDamageTaken) * 100));
				auto text = ReplaceStr(global->config->damageMessage, L"%victim", victim.value());
				text = ReplaceStr(text, L"%player", inflictor.value());
				text = ReplaceStr(text, L"%percent", std::to_wstring(percent));
				Hk::Message::FMsgS(system, global->config->messageStyle.Apply(text));
			}
		}

		if (clientKiller == clientVictim) // Self-destruction does not count as a kill
			return;

		if (killer.has_error())
			return;

		const auto victimName = victim.has_value() ? victim.value() : L"";
		SendKillMessage(system, global->config->killStreakMessages, global->killStreaks[clientKiller], killer.value(), victimName);
		if (const auto kills = Hk::Player::GetPvpKills(clientKiller); kills.has_value())
			SendKillMessage(system, global->config->milestoneMessages, kills.value(), killer.value(), victimName);
	}

	/** @ingroup KillTracker
	 * @brief Disconnect hook. Clears all the info we are tracking
	 */
	void Disconnect(ClientId& client, [[maybe_unused]] EFLConnection conn)
	{
		if (global->config->showDamage)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
		}
		global->killStreaks.erase(client);
	}

	/** @ingroup KillTracker
	 * @brief PlayerLaunch hook. Clears damage tracking
	 */
	void PlayerLaunch([[maybe_unused]] ShipId shipId, ClientId& client)
	{
		if (global->config->showDamage)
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
		if (global->config->showDamage)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
		}
	}

	const std::vector commands = {
	    PlayerCommand(L"/kills", L"[charname]", UserCmd_Kills, L"Shows how many pvp kills you (or the player you named) have, and the title for them."),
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
	}
} // namespace Plugins::KillTracker

using namespace Plugins::KillTracker;

REFL_AUTO(type(KillMessage), field(kills, AttrHelp("The message is shown when the player has reached this number of kills.")),
    field(message, AttrHelp("%killer, %victim and %kills are replaced.")));
REFL_AUTO(type(KillTitle), field(kills, AttrHelp("Players get the title when they have reached this number of kills.")),
    field(title, AttrHelp("What /kills shows.")));
REFL_AUTO(type(Config), field(showNpcKills, AttrHelp("With /kills, players also see how many NPCs of each ship they have killed.")),
    field(showDamage, AttrHelp("Tells everyone in the system who did the most damage when a player is killed.")),
    field(damageMessage, AttrHelp("What they are told. %victim, %player, who did the most damage, and %percent are replaced.")),
    field(killStreakMessages, AttrHelp("Messages for kills without dying.")), field(milestoneMessages, AttrHelp("Messages for all kills of a player.")),
    field(titles, AttrHelp("Titles for all kills of a player. /kills shows the highest one that the player has reached.")),
    field(messageStyle, AttrHelp("What all these messages look like.")));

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
