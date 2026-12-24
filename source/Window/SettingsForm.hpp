#pragma once
#include "Window/ValueEditor.hpp"

namespace Window
{
	//! The settings of a group, one below the other, each with its explanation
	class SettingsForm final : public Panel
	{
		struct Entry
		{
			const SettingInfo* info = nullptr;
			std::unique_ptr<ValueEditor> editor; // nothing if it has its own place in the tree
			HWND title = nullptr;                // only if the editor does not show the name
			HWND help = nullptr;
			HWND open = nullptr;
		};

		const bool hasColumns_;
		std::vector<Entry> entries_;
		std::string key_; // which group this is
		int scroll_ = 0;
		int height_ = 0; // of everything, also of what can't be seen

		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override;
		void OnSize(int width, int height) override;
		//! Returns how high the entry is.
		static int Place(const Entry& entry, int x, int y, int width);
		int GetVisibleHeight() const;
		void ScrollTo(int position);
		void ShowScrollBar() const;

	  public:
		//! With columns, several settings are next to each other if there is enough space.
		explicit SettingsForm(bool hasColumns = false) : hasColumns_(hasColumns) {}

		//! The key tells which group this is. The function is called with the name of a part of the group that can't be shown here.
		void ShowGroup(const std::string& key, const SettingInfo& group, const nlohmann::json& values, const std::function<void(const std::string&)>& open);
		void Clear();
		int GetContentHeight() const { return height_; }

		//! Takes over what was changed. Returns what is wrong if there is a mistake.
		std::wstring Take(nlohmann::json& values);
	};
} // namespace Window
