#pragma once
#include "Window/SettingsForm.hpp"

namespace Window
{
	//! Shows what is in a map or in a list as a table, and below it the settings of the chosen row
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

		bool IsMap() const { return info_ && info_->kind == SettingInfo::Kind::Map; }
		std::string GetKeyName() const { return row_.parts.front().name; }
		nlohmann::json ToRow(const Path& path) const;
		void DescribeRow();
		std::vector<Column> GetColumns(int width) const;

		void ShowRows();
		void ShowSelected();
		void Select(const Path& path);
		bool TakeAndReport();
		void ChangeSelection();
		void Open(const std::string& part);

		void AddItem(bool isCopy);
		void RemoveItem();
		void MoveItem(int by);

		void OnCreate() override;
		void OnSize(int width, int height) override;
		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override;

	  public:
		//! The function is called with the path of what should be shown in the tree.
		void OnOpen(std::function<void(const std::string&)> handler) { open_ = std::move(handler); }
		//! The function is called with what is wrong with what was entered, or with an empty text.
		void OnReport(std::function<void(const std::wstring&)> handler) { report_ = std::move(handler); }
		void OnChange(std::function<void()> handler) { onChange_ = std::move(handler); }

		void ShowItems(const std::string& key, const SettingInfo& info, nlohmann::json& items);
		//! Has to be called before what is shown is deleted.
		void Clear();
		//! Takes over what was entered. Returns what is wrong if there is a mistake.
		std::wstring Take();
	};
} // namespace Window
