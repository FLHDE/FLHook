#pragma once

#include <FLHook.hpp>

namespace Plugins::ReputationRules
{
	//! What is done with a reputation that does not fit
	enum class Limit
	{
		Exactly,
		AtLeast,
		AtMost,
	};

	//! What a faction has to think of a player
	struct Rule final : Reflectable
	{
		Rule() = default;
		Rule(std::string faction, Limit limit, float value) : faction(std::move(faction)), limit(limit), value(value) {}

		std::string faction = "li_n_grp";
		Limit limit = Limit::AtLeast;
		float value = 0.7f;
	};

	//! Configurable fields for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/reputation_rules.json"; }
		std::map<std::wstring, std::vector<Rule>> tags = {{L"[LN]", {{"li_n_grp", Limit::AtLeast, 0.7f}, {"fc_lr_grp", Limit::AtMost, -0.7f}}}};
		std::map<std::string, std::vector<Rule>> items = {{"armor_scale_10", {{"fc_ln_grp", Limit::AtMost, 0.0f}}}};
		bool logChanges = false;
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
	};
} // namespace Plugins::ReputationRules
