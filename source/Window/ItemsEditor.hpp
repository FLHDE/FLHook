#pragma once
#include "Window/SettingsForm.hpp"

namespace Window
{
	/** @brief Shows what is in a map or in a list as a table, and below it the settings of the chosen row. */
	class ItemsEditor final : public Panel
	{
		using Path = nlohmann::json::json_pointer;

		std::string key_; // which map or list this is
		const SettingInfo* info_ = nullptr;
		nlohmann::json* items_ = nullptr;
		bool hasColumns_ = false; // whether the table already has the columns for it
		SettingInfo row_;         // describes a row as a group. In a map, the name belongs to it too.
		std::wstring shown_;      // the key of the row that is in the form, which is its path
		std::function<void(const std::string&)> open_;
		std::function<void(const std::wstring&)> report_;
		std::function<void()> onChange_;

		List list_;
		SettingsForm form_ {true};
		HWND add_ = nullptr;
		HWND copy_ = nullptr;
		HWND remove_ = nullptr;
		HWND up_ = nullptr;
		HWND down_ = nullptr;
		HWND empty_ = nullptr;

		/**
		 * @brief Checks whether the items have names.
		 * @return True if that is the case.
		 */
		bool IsMap() const { return info_ && info_->kind == SettingInfo::Kind::Map; }

		/**
		 * @brief Finds what the names of the items are called.
		 * @return The name of the first column.
		 */
		std::string GetKeyName() const { return row_.parts.front().name; }

		/**
		 * @brief Finds the values of an item for its row in the table and for the form.
		 * @param path Where the item is in the setting.
		 * @return The values with their names.
		 */
		nlohmann::json ToRow(const Path& path) const;

		/** @brief Finds out which columns the table needs. */
		void DescribeRow();

		/**
		 * @brief Calculates the columns. Those for texts get wider if there is space for it.
		 * @param width The width of the table on a normal screen.
		 * @return The columns.
		 */
		std::vector<Column> GetColumns(int width) const;

		/** @brief Fills the table with all items. */
		void ShowRows();

		/** @brief Shows the form for the selected item. */
		void ShowSelected();

		/**
		 * @brief Selects an item, and shows its form.
		 * @param path Where the item is in the setting.
		 */
		void Select(const Path& path);

		/**
		 * @brief Takes over what was entered, and reports what is wrong with it.
		 * @return False if there is a mistake.
		 */
		bool TakeAndReport();

		/** @brief Called when another row is selected. Goes back to the row before if there is a mistake in what was entered. */
		void ChangeSelection();

		/**
		 * @brief Opens a part of the item that has a place of its own in the tree.
		 * @param part The name of the part.
		 */
		void Open(const std::string& part);

		/**
		 * @brief Adds an item.
		 * @param isCopy Whether it is a copy of the selected one, and not a new one.
		 */
		void AddItem(bool isCopy);

		/** @brief Removes the selected item. */
		void RemoveItem();

		/**
		 * @brief Moves the selected item up or down.
		 * @param by The number of places. It is negative to move it up.
		 */
		void MoveItem(int by);

		void OnCreate() override;
		void OnSize(int width, int height) override;
		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override;

	  public:
		/**
		 * @brief Calls a function to show something in the tree.
		 * @param handler Gets the path of what should be shown.
		 */
		void OnOpen(std::function<void(const std::string&)> handler) { open_ = std::move(handler); }

		/**
		 * @brief Calls a function when what was entered has been checked.
		 * @param handler Gets what is wrong with it, or an empty text.
		 */
		void OnReport(std::function<void(const std::wstring&)> handler) { report_ = std::move(handler); }

		/**
		 * @brief Calls a function when something was changed.
		 * @param handler The function.
		 */
		void OnChange(std::function<void()> handler) { onChange_ = std::move(handler); }

		/**
		 * @brief Shows a setting that is a list or a map.
		 * @param key Which setting this is.
		 * @param info The description of the setting.
		 * @param items The items, which are changed directly.
		 */
		void ShowItems(const std::string& key, const SettingInfo& info, nlohmann::json& items);

		/** @brief Removes what is shown. Has to be called before that is deleted. */
		void Clear();

		/**
		 * @brief Takes over what was entered.
		 * @return What is wrong if there is a mistake, or an empty text.
		 */
		std::wstring Take();
	};
} // namespace Window
