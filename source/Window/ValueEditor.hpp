#pragma once
#include "Window/Field.hpp"

namespace Window
{
	//! The controls for one setting: a value, a list of values, or a small group of values next to each other
	class ValueEditor
	{
		struct Part
		{
			const SettingInfo* info = nullptr;
			std::unique_ptr<Field> field;
			std::wstring shown; // to see whether it was changed
		};

		bool isGroup_;
		std::vector<Part> parts_;

	  public:
		//! The name is only shown for something that is not a group, because the values of a group have their own names.
		ValueEditor(Panel& panel, const SettingInfo& info, const std::wstring& name);

		bool IsGroup() const { return isGroup_; }
		//! Returns how high it is.
		int Move(int x, int y, int width) const;
		void Show(const nlohmann::json& value);
		//! Takes over what was entered, or only what was changed. Returns what is wrong if there is a mistake.
		std::wstring Take(nlohmann::json& value, bool onlyChanged);
	};
} // namespace Window
