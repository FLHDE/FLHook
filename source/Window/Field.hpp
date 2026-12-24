#pragma once
#include "Window/Controls.hpp"

namespace Window
{
	//! Describes one value that can be entered.
	struct FieldInfo
	{
		enum class Kind
		{
			Text,
			Number,
			Switch, // "on" or "off"
			Choice, // one of the choices
			Color,  // e.g. "#FF8000"
			Lines,  // several texts, one in each line
		};

		std::wstring name;
		Kind kind = Kind::Text;
		bool isOptional = false;
		bool isOneWord = false;
		bool isCharacter = false; // offers the players who are online
		GameList list = GameList::None;
		std::vector<std::wstring> choices; // for a text, these are only suggestions
	};

	//! Adds the name that players see, if there is one: "li01 - New York"
	std::wstring AddName(GameList list, const std::wstring& nickname);
	//! Returns whether the nickname is in the list. Is also true for an empty text, and if the list could not be read.
	bool IsKnown(GameList list, const std::wstring& nickname);

	//! The control to enter a value, with its name above it. What it looks like depends on the kind of the value.
	class Field
	{
		Panel& panel_;
		FieldInfo info_;
		HWND label_ = nullptr;
		HWND control_ = nullptr;
		HWND search_ = nullptr; // only for long lists

		bool HasDropDown() const;
		void FillList() const;
		void AddSearchButton();
		void ChooseColor() const;

	  public:
		//! With the label, not made larger yet
		static constexpr int HEIGHT = ROW + 18;

		Field(Panel& panel, FieldInfo info);
		~Field();
		Field(const Field&) = delete;
		Field& operator=(const Field&) = delete;

		const FieldInfo& GetInfo() const { return info_; }
		//! The width that fits to what is entered
		int GetWidth() const;
		int GetHeight() const { return info_.kind == FieldInfo::Kind::Lines ? HEIGHT + 4 * ROW : HEIGHT; }
		//! The label can be wider than what is below it.
		void Move(int x, int y, int width, int labelWidth = 0) const;

		std::wstring GetValue() const;
		void SetValue(const std::wstring& value) const;
		//! Returns why the value can't be used, or an empty text.
		std::wstring GetMistake() const;
	};
} // namespace Window
