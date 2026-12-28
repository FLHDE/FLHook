#include "KillTracker.hpp"

IMPORT uint damagedClientId;

namespace Plugins::KillTracker
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Lists which ships of NPCs a character has destroyed, and the total number of kills.
	 * @param client The player who reads it.
	 * @param character The player that it is about.
	 * @param kills How many players they have killed.
	 */
	void PrintNPCKills(uint client, const PlayerRef& character, int kills)
	{
		const auto lines = Hk::Player::ReadCharFile(character);
		if (HasFailed(client, lines))
			return;

		for (const auto& line : lines.value())
		{
			if (std::wstring lineName = Trim(GetParam(line, '=', 0)); lineName == L"ship_type_killed")
			{
				uint shipArchId = ToUInt(GetParam(line, '=', 1));
				int count = ToInt(GetParam(line, ',', 1));
				kills += count;
				const Archetype::Ship* ship = Archetype::GetShip(shipArchId);
				if (!ship)
					continue;
				PrintUserCmdText(client, std::format(L"NPC kills:  {} {}", Hk::Message::GetWStringFromIdS(ship->iIdsName), count));
			}
		}
		PrintUserCmdText(client, std::format(L"Total kills: {}", kills));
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
	void UserCmdKills(ClientId client, const std::optional<OnlinePlayer>& player)
	{
		ClientId clientId = player ? player->client : client;

		const auto kills = Hk::Player::GetPvpKills(clientId);
		const auto rank = Hk::Player::GetRank(clientId);
		if (HasFailed(client, kills) || HasFailed(client, rank))
			return;

		PrintUserCmdText(client, std::format(L"PvP kills: {}", kills.value()));
		if (const auto title = GetTitle(static_cast<uint>(std::max(kills.value(), 0))); !title.empty())
			PrintUserCmdText(client, std::format(L"Title: {}", title));
		if (global->config.showNpcKills)
			PrintNPCKills(client, clientId, kills.value());
		PrintUserCmdText(client, std::format(L"Level: {}", rank.value()));
	}

	/**
	 * @brief Called when a ship was destroyed. Counts the kill for the player.
	 * @param damage The damage that has destroyed the ship.
	 * @param inspect The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed(DamageList** damage, const DWORD** inspect, const uint& kill)
	{
		const CShip* ship = Hk::Player::CShipFromShipDestroyed(inspect);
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
	 * @param subObjectId The part that was hit.
	 * @param newHitPoints What is left of it.
	 * @param fate Whether this part breaks off or explodes.
	 */
	void AddDamageEntry(
	    const DamageList** damageList, const ushort& subObjectId, const float& newHitPoints, [[maybe_unused]] const enum DamageEntry::SubObjFate& fate)
	{
		if (global->config.showDamage && damagedClientId && subObjectId == 1)
		{
			if (const auto& inflictor = (*damageList)->inflictorPlayerId; inflictor && damagedClientId && inflictor != damagedClientId)
			{
				float healthLost = global->lastPlayerHealth[damagedClientId] - newHitPoints;
				global->damageArray[inflictor][damagedClientId] += healthLost;
			}
			global->lastPlayerHealth[damagedClientId] = newHitPoints;
		}
	}

	/**
	 * @brief Forgets the damage that a player has taken.
	 * @param victim The player.
	 */
	void ClearDamageTaken(ClientId& victim)
	{
		for (auto& damageDealt : global->damageArray)
			damageDealt[victim] = 0.0f;
	}

	/**
	 * @brief Forgets the damage that a player has done.
	 * @param inflictor The player.
	 */
	void ClearDamageDone(ClientId& inflictor)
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
			ClearDamageTaken(clientVictim);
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
	 * @param connection How the connection has ended.
	 */
	void Disconnect(ClientId& client, [[maybe_unused]] const EFLConnection& connection)
	{
		if (global->config.showDamage)
		{
			ClearDamageTaken(client);
			ClearDamageDone(client);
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
			ClearDamageTaken(client);
			ClearDamageDone(client);
			if (const auto shipArchId = Hk::Player::GetShipID(client); shipArchId.has_value())
				global->lastPlayerHealth[client] = Archetype::GetShip(shipArchId.value())->fHitPoints * Players[client].fRelativeHealth;
		}
	}

	/**
	 * @brief Forgets the damage and the kills from before, when a player selects a character.
	 * @param characterId The character file.
	 * @param client The player.
	 */
	void CharacterSelect([[maybe_unused]] CHARACTER_ID const& characterId, ClientId& client)
	{
		global->killStreaks.erase(client);
		if (global->config.showDamage)
		{
			ClearDamageTaken(client);
			ClearDamageDone(client);
		}
	}

	const std::vector commands = {
	    PlayerCommand(L"/kills", L"[player]", UserCmdKills, L"Shows how many pvp kills you (or the player you named) have, and the title for them."),
	};

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		for (auto& damages : global->damageArray)
			damages.fill(0.0f);
	}
} // namespace Plugins::KillTracker

using namespace Plugins::KillTracker;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Kill Tracker");
	info->SetShortName("kill_tracker");
	info->SetDescription(
	    "Counts how many players each character has killed, gives them titles for it, and tells who did the most damage to a destroyed player.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	info->AddHook(HookedCall::IEngine__AddDamageEntry, &AddDamageEntry, HookStep::After);
	info->AddHook(HookedCall::IEngine__SendDeathMessage, &SendDeathMessage);
	info->AddHook(HookedCall::IServerImpl__DisConnect, &Disconnect);
	info->AddHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	info->AddHook(HookedCall::IServerImpl__CharacterSelect, &CharacterSelect);
}
