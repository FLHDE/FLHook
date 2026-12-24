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
		Limit limit = Limit::AtLeast;
		float value = 0.7f;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/reputation_rules.json"; }
		std::map<std::wstring, std::vector<Rule>> tags = {{L"[LN]", {{"li_n_grp", Limit::AtLeast, 0.7f}, {"fc_lr_grp", Limit::AtMost, -0.7f}}}};
		std::map<std::string, std::vector<Rule>> items = {{"armor_scale_10", {{"fc_ln_grp", Limit::AtMost, 0.0f}}}};
		bool logChanges = false;
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::ReputationRules
