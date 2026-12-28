#include "ReputationRules.hpp"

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
	info->SetDescription("Sets or limits what factions think of players who have a tag in their name, or an item mounted.");
	info->SetSettings<Config>();
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	info->AddHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch, HookStep::After);
	info->AddHook(HookedCall::IServerImpl__BaseEnter, &BaseEnter, HookStep::After);
}
