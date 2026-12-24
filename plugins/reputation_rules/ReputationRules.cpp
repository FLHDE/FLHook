#include "ReputationRules.h"

namespace Plugins::ReputationRules
{
	const auto global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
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
			const auto faction = stows(rule.faction);
			const auto reputation = Hk::Player::GetRep(client, faction);
			if (reputation.has_error() || Fits(rule, reputation.value()))
				continue;

			Hk::Player::SetRep(client, faction, rule.value);
			if (global->config.logChanges)
			{
				AddLog(LogType::Normal,
				    LogLevel::Info,
				    std::format("Changed the reputation of {} with {} from {:.2f} to {:.2f}", wstos(name), rule.faction, reputation.value(), rule.value));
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

REFL_AUTO(type(Rule), field(faction, AttrPick(GameList::Factions), AttrHelp("Whose opinion of the player this is about.")),
    field(limit, AttrHelp("Exactly always sets this value. The others only change it if it is lower or higher than allowed.")),
    field(value, AttrMin {-1.0f}, AttrMax {1.0f}, AttrHelp("From -1, which is hostile, to 1, which is friendly.")));
REFL_AUTO(type(Config),
    field(tags, AttrColumns("Tag", "Reputations"),
        AttrHelp("For players with this in their name, for example [LN]. Small and large letters matter. It is checked whenever they dock or undock.")),
    field(items, AttrPick(GameList::Equipment), AttrColumns("Item", "Reputations"), AttrHelp("The same for players who have this item mounted.")),
    field(logChanges, AttrHelp("Writes to the log when a reputation is changed.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("Reputation Rules");
	pi->shortName("reputation_rules");
	pi->description("Sets or limits what factions think of players who have a tag in their name, or an item mounted.");
	pi->settings<Config>();
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter, HookStep::After);
}
