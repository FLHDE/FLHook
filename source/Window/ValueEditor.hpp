#pragma once
#include "Window/Field.hpp"

namespace Window
{
	/** @brief The controls for one setting: a value, a list of values, or a small group of values next to each other. */
	class ValueEditor
	{
		/** @brief A field, and the value that it belongs to. */
		struct Part
		{
			const SettingInfo* info = nullptr;
			std::unique_ptr<Field> field;
			std::wstring shown; // to see whether it was changed
		};

		bool isGroup_;
		std::vector<Part> parts_;

	  public:
		/**
		 * @brief Creates the fields for a setting.
		 * @param panel The panel that it is a part of.
		 * @param info The description of the setting.
		 * @param name The label. It is only shown for something that is not a group, because the values of a group have their own names.
		 */
		ValueEditor(Panel& panel, const SettingInfo& info, const std::wstring& name);

		/**
		 * @brief Checks whether there are several fields.
		 * @return True if that is the case.
		 */
		bool IsGroup() const { return isGroup_; }

		/**
		 * @brief Moves the fields.
		 * @param x The left side in pixels.
		 * @param y The upper side in pixels.
		 * @param width The width.
		 * @return The height in pixels.
		 */
		int Move(int x, int y, int width) const;

		/**
		 * @brief Shows a value.
		 * @param value The value in the file.
		 */
		void Show(const nlohmann::json& value);

		/**
		 * @brief Takes over what was entered.
		 * @param value The value in the file, which is changed.
		 * @param onlyChanged Whether it leaves out what is the same as before.
		 * @return What is wrong if there is a mistake, or an empty text.
		 */
		std::wstring Take(nlohmann::json& value, bool onlyChanged);
	};
} // namespace Window
