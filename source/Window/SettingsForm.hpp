#pragma once
#include "Window/ValueEditor.hpp"

namespace Window
{
	/** @brief The settings of a group, one below the other, each with its explanation. */
	class SettingsForm final : public Panel
	{
		/** @brief A setting in the form. */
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

		/**
		 * @brief Moves everything of one setting.
		 * @param entry The setting.
		 * @param x The left side in pixels.
		 * @param y The upper side in pixels.
		 * @param width The width.
		 * @return The height in pixels.
		 */
		static int Place(const Entry& entry, int x, int y, int width);

		/**
		 * @brief Finds how much of the form can be seen.
		 * @return The height in pixels.
		 */
		int GetVisibleHeight() const;

		/**
		 * @brief Scrolls the form.
		 * @param position The part that is at the top, in pixels.
		 */
		void ScrollTo(int position);

		/** @brief Updates the scroll bar. */
		void ShowScrollBar() const;

	  public:
		/**
		 * @brief Prepares the form.
		 * @param hasColumns Whether several settings are next to each other if there is enough space.
		 */
		explicit SettingsForm(bool hasColumns = false) : hasColumns_(hasColumns) {}

		/**
		 * @brief Shows a group of settings.
		 * @param key Which group this is. If it is the same as before, the form stays scrolled where it is.
		 * @param group The description of the group.
		 * @param values The values of the group.
		 * @param open Called with the name of a part of the group that can't be shown here.
		 */
		void ShowGroup(const std::string& key, const SettingInfo& group, const nlohmann::json& values, const std::function<void(const std::string&)>& open);

		/** @brief Removes all settings. */
		void Clear();

		/**
		 * @brief Finds how high all settings are together.
		 * @return The height in pixels.
		 */
		int GetContentHeight() const { return height_; }

		/**
		 * @brief Takes over what was changed.
		 * @param values The values of the group, which are changed.
		 * @return What is wrong if there is a mistake, or an empty text.
		 */
		std::wstring Take(nlohmann::json& values);
	};
} // namespace Window
