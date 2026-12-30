#pragma once
#include "Window/Controls.hpp"

namespace Window
{
	/** @brief Describes one value that can be entered. */
	struct FieldInfo
	{
		/** @brief What can be entered. */
		enum class Kind
		{
			Text,
			Number,
			Switch, // "on" or "off"
			Choice, // one of the choices
			Color,  // e.g. "#FF8000"
			File,   // the path of a file that is written
			Lines,  // several texts, one in each line
		};

		std::wstring name;
		Kind kind = Kind::Text;
		bool isOptional = false;
		bool isOneWord = false;
		bool isPlayer = false; // offers the players who are online
		GameList list = GameList::None;
		std::vector<std::wstring> choices; // for a text, these are only suggestions
	};

	/**
	 * @brief Adds the name that players see to a nickname, if there is one.
	 * @param list The list of the game that it is from.
	 * @param nickname The nickname.
	 * @return For example "New York (li01)".
	 */
	std::wstring AddName(GameList list, const std::wstring& nickname);

	/**
	 * @brief Checks whether a nickname is in a list. This is also true for an empty text, and if the list could not be read.
	 * @param list The list of the game.
	 * @param nickname The nickname.
	 * @return True if that is the case.
	 */
	bool IsKnown(GameList list, const std::wstring& nickname);

	/** @brief The control to enter a value, with its name above it. What it looks like depends on the kind of the value. */
	class Field
	{
		Panel& panel_;
		FieldInfo info_;
		HWND label_ = nullptr;
		HWND control_ = nullptr;
		HWND search_ = nullptr; // only for long lists, colors and files
		std::vector<Row> rows_; // what can be chosen from a list of the game: the names and the nicknames
		int nameWidth_ = 0;     // of the longest name in it, in pixels

		/**
		 * @brief Checks whether the field offers a list to choose from.
		 * @return True if that is the case.
		 */
		bool HasDropDown() const;

		/** @brief Fills the list to choose from. */
		void FillList();

		/** @brief Fills the list to choose from with things of the game. */
		void FillGameList();

		/**
		 * @brief Draws a thing of the game in the list to choose from. The names and the nicknames are columns.
		 * @param item The row, and where it is drawn.
		 */
		void DrawRow(const DRAWITEMSTRUCT& item) const;

		/** @brief Adds the button that opens a window to search in the list of the game. */
		void AddSearchButton();

		/** @brief Opens the window of Windows to choose a color. */
		void ChooseColor() const;

		/** @brief Opens the window of Windows to choose where a file is saved. */
		void ChooseFile() const;

	  public:
		// With the label, not made larger yet
		static constexpr int HEIGHT = ROW + 18;

		/**
		 * @brief Creates the controls of the field.
		 * @param panel The panel that it is a part of.
		 * @param info What can be entered.
		 */
		Field(Panel& panel, FieldInfo info);

		/** @brief Removes the controls of the field. */
		~Field();
		Field(const Field&) = delete;
		Field& operator=(const Field&) = delete;

		/**
		 * @brief What can be entered.
		 * @return The description of the field.
		 */
		const FieldInfo& GetInfo() const { return info_; }

		/**
		 * @brief Finds the width that fits to what is entered.
		 * @return The width on a normal screen.
		 */
		int GetWidth() const;

		/**
		 * @brief Finds how high the field is with its label.
		 * @return The height on a normal screen.
		 */
		int GetHeight() const { return info_.kind == FieldInfo::Kind::Lines ? HEIGHT + 4 * ROW : HEIGHT; }

		/**
		 * @brief Moves the controls of the field.
		 * @param x The left side in pixels.
		 * @param y The upper side in pixels.
		 * @param width The width.
		 * @param labelWidth The width of the label, if it can be wider than the field.
		 */
		void Move(int x, int y, int width, int labelWidth = 0) const;

		/**
		 * @brief Shows or hides the field.
		 * @param isVisible Whether it can be seen.
		 */
		void Show(bool isVisible) const;

		/**
		 * @brief Calls a function when one of the choices is chosen. Only for fields with choices.
		 * @param handler The function.
		 */
		void OnChoice(std::function<void()> handler) const;

		/**
		 * @brief Reads what was entered.
		 * @return The value, without the name that AddName has added.
		 */
		std::wstring GetValue() const;

		/**
		 * @brief Shows a value.
		 * @param value The value.
		 */
		void SetValue(const std::wstring& value) const;

		/**
		 * @brief Checks what was entered.
		 * @return Why it can't be used, or an empty text.
		 */
		std::wstring GetMistake() const;
	};
} // namespace Window
