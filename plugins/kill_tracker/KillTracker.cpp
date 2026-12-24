#include "KillTracker.h"

IMPORT uint g_DmgTo;

namespace Plugins::KillTracker
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Lists which ships of NPCs a character has destroyed.
	 * @param client The player who reads it.
	 * @param charFile The name of the character.
	 * @param numKills Receives how many they are.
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

	/**
	 * @brief Finds the title with the most kills that the player has reached.
	 * @param kills The kills of the player.
	 * @return The title, or an empty text if they have not reached any.
	 */
	static std::wstring GetTitle(uint kills)
	{
		const KillTitle* best = nullptr;
		for (const auto& title : global->config.titles)
		{
			if (title.kills <= kills && (!best || title.kills >= best->kills))
				best = &title;
		}
		return best ? best->title : L"";
	}

	/**
	 * @brief The command /kills: shows how many players somebody has killed.
	 * @param client The player.
	 * @param player The player that it is about. Without one, it is the player who has typed it.
	 */
	void UserCmd_Kills(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		ClientId clientId = player ? player->client : client;

		int numKills = Hk::Player::GetPvpKills(clientId).value();
		PrintUserCmdText(client, std::format(L"PvP kills: {}", numKills));
		if (const auto title = GetTitle(static_cast<uint>(std::max(numKills, 0))); !title.empty())
			PrintUserCmdText(client, std::format(L"Title: {}", title));
		if (global->config.showNpcKills)
		{
			std::wstring printCharname = Hk::Client::GetCharacterNameByID(clientId).value();
			PrintNPCKills(client, printCharname, numKills);
		}
		int rank = Hk::Player::GetRank(clientId).value();
		PrintUserCmdText(client, std::format(L"Level: {}", rank));
	}

	/**
	 * @brief Called when a ship was destroyed. Counts the kill for the player.
	 * @param damage The damage that has destroyed the ship.
	 * @param ecx The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** ecx, const uint& kill)
	{
		const CShip* ship = Hk::Player::CShipFromShipDestroyed(ecx);
		const ClientId victim = ship->GetOwnerPlayer();
		if (kill != 1 || !victim)
			return;

		global->killStreaks.erase(victim);
		if (const ClientId killer = Hk::Player::GetKiller(*damage, ship))
		{
			Hk::Player::IncrementPvpKills(killer);
			global->killStreaks[killer]++;
		}
	}

	/**
	 * @brief Called when something is damaged. Counts the damage for the player who did it.
	 * @param damageList The damage.
	 * @param subObjId The part that was hit.
	 * @param newHitPoints What is left of it.
	 */
	void AddDamageEntry(
	    const DamageList** damageList, const ushort& subObjId, const float& newHitPoints, [[maybe_unused]] const enum DamageEntry::SubObjFate& fate)
	{
		if (global->config.showDamage && g_DmgTo && subObjId == 1)
		{
			if (const auto& inflictor = (*damageList)->inflictorPlayerId; inflictor && g_DmgTo && inflictor != g_DmgTo)
			{
				float hpLost = global->lastPlayerHealth[g_DmgTo] - newHitPoints;
				global->damageArray[inflictor][g_DmgTo] += hpLost;
			}
			global->lastPlayerHealth[g_DmgTo] = newHitPoints;
		}
	}

	/**
	 * @brief Forgets the damage that a player has taken.
	 * @param victim The player.
	 */
	void clearDamageTaken(ClientId& victim)
	{
		for (auto& damageDealt : global->damageArray)
			damageDealt[victim] = 0.0f;
	}

	/**
	 * @brief Forgets the damage that a player has done.
	 * @param inflictor The player.
	 */
	void clearDamageDone(ClientId& inflictor)
	{
		global->damageArray[inflictor].fill(0.0f);
	}

	/**
	 * @brief Tells everyone in the system if a player has reached a number of kills for which there is a message.
	 * @param system The system.
	 * @param messages The messages from the settings.
	 * @param kills The kills of the player.
	 * @param killer The player who has killed the other one.
	 * @param victim The player who has died.
	 */
	static void SendKillMessage(SystemId system, const std::vector<KillMessage>& messages, uint kills, const std::wstring& killer, const std::wstring& victim)
	{
		const auto message = std::ranges::find(messages, kills, &KillMessage::kills);
		if (message == messages.end())
			return;

		auto text = ReplaceStr(message->message, L"%killer", killer);
		text = ReplaceStr(text, L"%victim", victim);
		text = ReplaceStr(text, L"%kills", std::to_wstring(kills));
		Hk::Message::FMsgS(system, global->config.messageStyle.Apply(text));
	}

	/**
	 * @brief Called when a player has died. Tells the others who has done the most damage, and whether the killer has reached something.
	 * @param message The message.
	 * @param system The system.
	 * @param clientVictim The player who has died.
	 * @param clientKiller The player who has killed them, if there is one.
	 */
	void SendDeathMessage([[maybe_unused]] const std::wstring& message, const SystemId& system, ClientId& clientVictim, ClientId& clientKiller)
	{
		const auto victim = Hk::Client::GetCharacterNameByID(clientVictim);
		const auto killer = Hk::Client::GetCharacterNameByID(clientKiller);

		if (global->config.showDamage && clientVictim && clientKiller)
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
				auto text = ReplaceStr(global->config.damageMessage, L"%victim", victim.value());
				text = ReplaceStr(text, L"%player", inflictor.value());
				text = ReplaceStr(text, L"%percent", std::to_wstring(percent));
				Hk::Message::FMsgS(system, global->config.messageStyle.Apply(text));
			}
		}

		if (clientKiller == clientVictim) // Self-destruction does not count as a kill
			return;

		if (killer.has_error())
			return;

		const auto victimName = victim.has_value() ? victim.value() : L"";
		SendKillMessage(system, global->config.killStreakMessages, global->killStreaks[clientKiller], killer.value(), victimName);
		if (const auto kills = Hk::Player::GetPvpKills(clientKiller); kills.has_value())
			SendKillMessage(system, global->config.milestoneMessages, kills.value(), killer.value(), victimName);
	}

	/**
	 * @brief Forgets a player who leaves the server.
	 * @param client The player.
	 * @param conn How the connection has ended.
	 */
	void Disconnect(ClientId& client, [[maybe_unused]] const EFLConnection& conn)
	{
		if (global->config.showDamage)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
		}
		global->killStreaks.erase(client);
	}

	/**
	 * @brief Forgets the damage from before, when a player has undocked.
	 * @param shipId The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] ShipId& shipId, ClientId& client)
	{
		if (global->config.showDamage)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
			if (const auto shipArchId = Hk::Player::GetShipID(client); shipArchId.has_value())
				global->lastPlayerHealth[client] = Archetype::GetShip(shipArchId.value())->fHitPoints * Players[client].fRelativeHealth;
		}
	}

	/**
	 * @brief Forgets the damage and the kills from before, when a player selects a character.
	 * @param cid The character file.
	 * @param client The player.
	 */
	void CharacterSelect([[maybe_unused]] CHARACTER_ID const& cid, ClientId& client)
	{
		global->killStreaks.erase(client);
		if (global->config.showDamage)
		{
			clearDamageTaken(client);
			clearDamageDone(client);
		}
	}

	const std::vector commands = {
	    PlayerCommand(L"/kills", L"[player]", UserCmd_Kills, L"Shows how many pvp kills you (or the player you named) have, and the title for them."),
	};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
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

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Kill Tracker");
	pi->shortName("kill_tracker");
	pi->description("Counts how many players each character has killed, gives them titles for it, and tells who did the most damage to a destroyed player.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IEngine__AddDamageEntry, &AddDamageEntry, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMessage);
	pi->emplaceHook(HookedCall::IServerImpl__DisConnect, &Disconnect);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect);
}
