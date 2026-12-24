#pragma once
#include "Window/Field.hpp"
#include "Window/Snapshot.hpp"

// Settings as the window shows them. They stay in the form that they have in the file, which is JSON.
namespace Window
{
	//! "cashThreshold" becomes "Cash threshold".
	std::wstring GetReadableName(const std::string& name);

	//! Whether there is one control for it: a single value, or a list of single values. All others get their own place in the tree.
	bool IsSimple(const SettingInfo& info);

	FieldInfo ToField(const SettingInfo& info, const std::wstring& name);
	std::wstring ToText(const SettingInfo& info, const nlohmann::json& value);
	//! Returns why the text can't be used if there is a mistake in it.
	cpp::result<nlohmann::json, std::wstring> FromText(const SettingInfo& info, const std::wstring& text);

	//! A short text that shows which of many this is, for example "li_elite, li_n_grp"
	std::wstring GetSummary(const SettingInfo& info, const nlohmann::json& value);

	//! Settings that are not in the file have their default value. Throws an exception if the file can't be read.
	nlohmann::json ReadSettings(const SettingsView& view);

	//! Writes the changes, as created by nlohmann::json::diff, to the file, and makes the server use them. Only for the thread of the game.
	void ChangeSettings(const SettingsView& view, const nlohmann::json& changes);
} // namespace Window
