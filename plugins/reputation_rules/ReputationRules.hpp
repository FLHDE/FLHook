#pragma once

#include <FLHook.hpp>

namespace Plugins::ReputationRules
{
	/** @brief What is done with a reputation that does not fit. */
	enum class Limit
	{
		Exactly,
		AtLeast,
		AtMost,
	};

	/** @brief What a faction has to think of a player. */
	struct Rule final : Reflectable
	{
		Rule() = default;
		Rule(std::string faction, Limit limit, float value) : faction(std::move(faction)), limit(limit), value(value) {}

		std::string faction = "li_n_grp";
		SETTING(faction, "Whose opinion of the player this is about.", Pick(GameList::Factions));

		Limit limit = Limit::AtLeast;
		SETTING(limit, "Exactly always sets this value. The others only change it if it is lower or higher than allowed.");

		float value = 0.7f;
		SETTING(value, "From -1, which is hostile, to 1, which is friendly.", Min(-1), Max(1));
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/reputation_rules.json"; }

		std::map<std::wstring, std::vector<Rule>> tags = {{L"[LN]", {{"li_n_grp", Limit::AtLeast, 0.7f}, {"fc_lr_grp", Limit::AtMost, -0.7f}}}};
		SETTING(tags, "For players with this in their name, for example [LN]. Small and large letters matter. It is checked whenever they dock or undock.",
		    Columns("Tag", "Reputations"));

		std::map<std::string, std::vector<Rule>> items = {{"armor_scale_10", {{"fc_ln_grp", Limit::AtMost, 0.0f}}}};
		SETTING(items, "The same for players who have this item mounted.", Pick(GameList::Equipment), Columns("Item", "Reputations"));

		bool shareWithGroup = false;
		SETTING(shareWithGroup, "When a player destroys a ship or station, everyone in the group gets the same change of their reputations.");

		float shareDistance = 10'000;
		SETTING(shareDistance, "How close the others in the group have to be for that, in metres.", Min(0));

		bool logChanges = false;
		SETTING(logChanges, "Writes to the log when a reputation is changed.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::ReputationRules
