#pragma once
#include "Window/Field.hpp"
#include "Window/Snapshot.hpp"

// Settings as the window shows them. They stay in the form that they have in the file, which is JSON.
namespace Window
{
	//! "cashThreshold" becomes "Cash threshold".
	std::wstring GetReadableName(const std::string& name);
	std::wstring GetName(const SettingInfo& info);

	//! Whether it fits into a form: a value, a list of values, or a small group of values. All others get their own place in the tree.
	bool IsSimple(const SettingInfo& info);

	FieldInfo ToField(const SettingInfo& info, const std::wstring& name);
	std::wstring ToText(const SettingInfo& info, const nlohmann::json& value);
	//! Returns why the text can't be used if there is a mistake in it.
	cpp::result<nlohmann::json, std::wstring> FromText(const SettingInfo& info, const std::wstring& text);

	//! Explains the setting. Also tells if a nickname does not exist, because the game would not say anything about it.
	std::wstring GetHelp(const SettingInfo& info, const nlohmann::json& value);

	//! The value as a short text for a table, with the names that players see
	std::wstring GetSummary(const SettingInfo& info, const nlohmann::json& value);
	//! A short text that shows which of many this is
	std::wstring GetItemName(const SettingInfo& info, const nlohmann::json& value);
	//! How wide a column of a table has to be for it
	int GetColumnWidth(const SettingInfo& info);
	//! What something from the list is called, for example "System"
	std::string GetListName(GameList list);

	//! Settings that are not in the file have their default value. Throws an exception if the file can't be read.
	nlohmann::json ReadSettings(const SettingsView& view);

	//! Writes the changes, as created by nlohmann::json::diff, to the file, and makes the server use them. Only for the thread of the game.
	void ChangeSettings(const SettingsView& view, const nlohmann::json& changes);
} // namespace Window
