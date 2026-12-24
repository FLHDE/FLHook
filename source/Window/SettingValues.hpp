#pragma once
#include "Window/Field.hpp"
#include "Window/Snapshot.hpp"

/** @brief Settings as the window shows them. They stay in the form that they have in the file, which is JSON. */
namespace Window
{
	/**
	 * @brief Makes the name of a setting readable.
	 * @param name The name, e.g. "cashThreshold".
	 * @return The readable name, e.g. "Cash threshold".
	 */
	std::wstring GetReadableName(const std::string& name);

	/**
	 * @brief Finds the name of a setting for the window.
	 * @param info The description of the setting.
	 * @return The name.
	 */
	std::wstring GetName(const SettingInfo& info);

	/**
	 * @brief Checks whether a setting fits into a form: a value, a list of values, or a small group of values. All others get their own place in the tree.
	 * @param info The description of the setting.
	 * @return True if that is the case.
	 */
	bool IsSimple(const SettingInfo& info);

	/**
	 * @brief Finds which field is needed for a setting.
	 * @param info The description of the setting.
	 * @param name The label of the field.
	 * @return The description of the field.
	 */
	FieldInfo ToField(const SettingInfo& info, const std::wstring& name);

	/**
	 * @brief Converts a value for a field.
	 * @param info The description of the setting.
	 * @param value The value in the file.
	 * @return The text.
	 */
	std::wstring ToText(const SettingInfo& info, const nlohmann::json& value);

	/**
	 * @brief Converts what was entered for the file.
	 * @param info The description of the setting.
	 * @param text The text.
	 * @return The value, or what is wrong with the text, or an error.
	 */
	cpp::result<nlohmann::json, std::wstring> FromText(const SettingInfo& info, const std::wstring& text);

	/**
	 * @brief Explains a setting. Also tells if a nickname does not exist, because the game would not say anything about it.
	 * @param info The description of the setting.
	 * @param value The value in the file.
	 * @return The text below the field.
	 */
	std::wstring GetHelp(const SettingInfo& info, const nlohmann::json& value);

	/**
	 * @brief Writes a value as a short text for a table, with the names that players see.
	 * @param info The description of the setting.
	 * @param value The value in the file.
	 * @return The text.
	 */
	std::wstring GetSummary(const SettingInfo& info, const nlohmann::json& value);

	/**
	 * @brief Writes a short text that shows which of many items this is.
	 * @param info The description of the setting.
	 * @param value The value of the item.
	 * @return The text.
	 */
	std::wstring GetItemName(const SettingInfo& info, const nlohmann::json& value);

	/**
	 * @brief Finds how wide a column of a table has to be for a setting.
	 * @param info The description of the setting.
	 * @return The width on a normal screen.
	 */
	int GetColumnWidth(const SettingInfo& info);

	/**
	 * @brief Finds what something from a list of the game is called.
	 * @param list The list.
	 * @return The name, for example "System".
	 */
	std::string GetListName(GameList list);

	/**
	 * @brief Reads a file with settings. Throws an exception if it can't be read.
	 * @param view The file and its settings.
	 * @return The settings. Those that are not in the file have their default value.
	 */
	nlohmann::json ReadSettings(const SettingsView& view);

	/**
	 * @brief Writes changes to a file with settings, and makes the server use them. Only for the thread of the game.
	 * @param view The file and its settings.
	 * @param changes The changes, as created by nlohmann::json::diff.
	 */
	void ChangeSettings(const SettingsView& view, const nlohmann::json& changes);
} // namespace Window
