#include "ReputationRules.hpp"

namespace Plugins::ReputationRules
{
	const auto global = std::make_unique<Global>();

	/** @brief The function of the game that changes the reputations of the player who has destroyed something. */
	using ChangeReputations = void(__stdcall*)(const void* object, const uint* killerShip);
	static ChangeReputations changeReputations;

	/** @brief What the plugin has changed in the game. */
	static PatchList patches;

	/**
	 * @brief Finds the ships of the others in the group of a player who are close to them.
	 * @param client The player.
	 * @return The ships.
	 */
	static std::vector<uint> GetShipsOfGroup(ClientId client)
	{
		std::vector<uint> ships;
		const auto members = Hk::Player::GetGroupMembers(client);
		if (members.has_error())
			return ships;

		const uint ownShip = ClientInfo[client].ship;
		for (const auto& member : members.value())
		{
			const uint ship = ClientInfo[member.client].ship;
			if (!ship || ship == ownShip || Players[member.client].systemId != Players[client].systemId)
				continue;
			const auto distance = Hk::Math::Distance3DByShip(ship, ownShip);
			if (distance.has_value() && distance.value() <= global->config.shareDistance)
				ships.push_back(ship);
		}
		return ships;
	}

	/**
	 * @brief The game calls this when a ship or station that it has created was destroyed. Does the same for the group as for the player.
	 * @param object What was destroyed.
	 * @param killerShip The ship that has destroyed it.
	 */
	static void __stdcall ChangeReputationsOfGroup(const void* object, const uint* killerShip)
	{
		changeReputations(object, killerShip);
		if (const auto killer = Hk::Client::GetClientIdByShip(*killerShip); killer.has_value())
		{
			for (const uint ship : GetShipsOfGroup(killer.value()))
				changeReputations(object, &ship);
		}
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		patches.Undo();
		if (global->config.shareWithGroup)
			patches.ReplaceCall(CONTENT_ADDR(0xBDA11), ChangeReputationsOfGroup, &changeReputations);
	}

	/**
	 * @brief Checks whether a reputation is what a rule asks for.
	 * @param rule The rule.
	 * @param reputation The reputation.
	 * @return True if that is the case.
	 */
	static bool Fits(const Rule& rule, float reputation)
	{
		switch (rule.limit)
		{
			case Limit::AtLeast:
				return reputation >= rule.value;
			case Limit::AtMost:
				return reputation <= rule.value;
			default:
				return std::abs(reputation - rule.value) < 0.001f;
		}
	}

	/**
	 * @brief Changes the reputations of a player that don't fit to some rules.
	 * @param client The player.
	 * @param name The name of the character, for the log.
	 * @param rules The rules.
	 */
	static void Apply(ClientId client, const std::wstring& name, const std::vector<Rule>& rules)
	{
		for (const auto& rule : rules)
		{
			const auto faction = ToWide(rule.faction);
			const auto reputation = Hk::Player::GetRep(client, faction);
			if (reputation.has_error() || Fits(rule, reputation.value()))
				continue;

			Hk::Player::SetRep(client, faction, rule.value);
			if (global->config.logChanges)
			{
				AddLog(LogType::Normal,
				    LogLevel::Info,
				    std::format("Changed the reputation of {} with {} from {:.2f} to {:.2f}", ToNarrow(name), rule.faction, reputation.value(), rule.value));
			}
		}
	}

	/**
	 * @brief Changes the reputations of a player that don't fit to any of the rules.
	 * @param client The player.
	 */
	static void CheckPlayer(ClientId client)
	{
		const auto name = Hk::Client::GetCharacterNameByID(client);
		if (name.has_error())
			return;

		for (const auto& [item, rules] : global->config.items)
		{
			if (Hk::Player::HasMounted(client, CreateID(item.c_str())))
				Apply(client, name.value(), rules);
		}

		// These come last, so that they count more than the items
		for (const auto& [tag, rules] : global->config.tags)
		{
			if (name.value().find(tag) != std::wstring::npos)
				Apply(client, name.value(), rules);
		}
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		CheckPlayer(client);
	}

	/**
	 * @brief Called when a player has docked.
	 * @param base The base.
	 * @param client The player.
	 */
	void BaseEnter([[maybe_unused]] const uint& base, ClientId& client)
	{
		CheckPlayer(client);
	}
} // namespace Plugins::ReputationRules

using namespace Plugins::ReputationRules;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Reputation Rules");
	info->SetShortName("reputation_rules");
	info->SetDescription(
	    "Sets or limits what factions think of players who have a tag in their name, or an item mounted. Groups can also share the reputation for "
	    "the ships that they destroy.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__PlayerLaunch, &PlayerLaunch, After);
	info->AddHook(IServerImpl__BaseEnter, &BaseEnter, After);
}
