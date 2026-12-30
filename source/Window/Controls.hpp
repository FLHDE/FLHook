#pragma once
#include "Global.hpp"

#include <CommCtrl.h>

#include <functional>
#include <map>
#include <optional>

/** @brief What the window is made of. These are the standard controls of Windows, which FLServer uses too, so they also work in Wine. */
namespace Window
{
	/**
	 * @brief Makes a size larger if Windows is set to show everything larger. All sizes in the code are for a normal screen.
	 * @param size The size on a normal screen.
	 * @return The size in pixels.
	 */
	int Scale(int size);

	constexpr int GAP = 8;
	constexpr int ROW = 24; // the height of a button or of a text field

	/**
	 * @brief The font of Windows for texts.
	 * @return The font.
	 */
	HFONT GetFont();

	/**
	 * @brief The font for titles.
	 * @return The font.
	 */
	HFONT GetTitleFont();

	/**
	 * @brief The font for the console.
	 * @return The font.
	 */
	HFONT GetConsoleFont();

	/**
	 * @brief Reads the text of a control.
	 * @param control The control.
	 * @return The text.
	 */
	std::wstring GetText(HWND control);

	/**
	 * @brief Changes the text of a control.
	 * @param control The control.
	 * @param text The text.
	 */
	void SetText(HWND control, const std::wstring& text);

	/**
	 * @brief Finds how high a control has to be to show all of its text.
	 * @param control The control.
	 * @param width The width.
	 * @return The height in pixels.
	 */
	int GetTextHeight(HWND control, int width);

	/**
	 * @brief Reads a number that was entered.
	 * @param text The text.
	 * @return The number, or nothing if it is something else.
	 */
	std::optional<double> ReadNumber(const std::wstring& text);

	/** @brief What was typed into a field to search. */
	class Search
	{
		std::vector<std::wstring> words_;

	  public:
		/**
		 * @brief Takes the text apart.
		 * @param text The words to search for.
		 */
		explicit Search(const std::wstring& text);

		/**
		 * @brief Checks whether something should be shown.
		 * @param text Everything that is known about it.
		 * @return True if all words are in it, in upper or lower case.
		 */
		bool Fits(const std::wstring& text) const;
	};

	// Is sent to the parents of a control if someone has got there with the Tab key. lParam is the control.
	constexpr UINT SHOW_CONTROL = WM_APP + 100;

	/** @brief A window that contains controls, and gets their messages. */
	class Panel
	{
		HWND window_ = nullptr;
		std::map<HWND, std::function<void(UINT event)>> commandHandlers_;
		std::map<HWND, std::function<LRESULT(NMHDR& message)>> notifyHandlers_;
		std::map<HWND, std::function<void(const DRAWITEMSTRUCT& item)>> drawHandlers_;

		/**
		 * @brief Called by Windows for everything that happens to a panel.
		 * @param window The window of the panel.
		 * @param message What has happened.
		 * @param wParam The first value of the message.
		 * @param lParam The second value of the message.
		 * @return What Windows gets as the answer.
		 */
		static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

	  public:
		Panel() = default;
		virtual ~Panel() = default;
		Panel(const Panel&) = delete;
		Panel& operator=(const Panel&) = delete;

		/** @brief Tells Windows about the class of our windows. Has to be called once before the first one is created. */
		static void RegisterClasses();

		/**
		 * @brief Creates the window of the panel.
		 * @param parent The window that it is a part of.
		 * @param title The title.
		 * @param style The style of the window.
		 * @param exStyle The extended style of the window.
		 * @param size The size in pixels.
		 */
		void Create(HWND parent, const wchar_t* title = L"", DWORD style = WS_CHILD | WS_CLIPCHILDREN, DWORD exStyle = WS_EX_CONTROLPARENT, SIZE size = {});

		/**
		 * @brief The window of the panel.
		 * @return Its handle.
		 */
		HWND Handle() const { return window_; }

		/**
		 * @brief Creates a control in this panel.
		 * @param type The class of the control.
		 * @param text The text.
		 * @param style The style of the control.
		 * @param exStyle The extended style of the control.
		 * @return The control.
		 */
		HWND Add(const wchar_t* type, const std::wstring& text, DWORD style, DWORD exStyle = 0);

		/**
		 * @brief Creates a text that can't be changed.
		 * @param text The text.
		 * @return The control.
		 */
		HWND AddLabel(const std::wstring& text);

		/**
		 * @brief Creates a title.
		 * @param text The text.
		 * @return The control.
		 */
		HWND AddTitle(const std::wstring& text);

		/**
		 * @brief Creates a button.
		 * @param text The text.
		 * @param onClick The function that is called for a click.
		 * @return The control.
		 */
		HWND AddButton(const std::wstring& text, std::function<void()> onClick);

		/**
		 * @brief Creates a field for text.
		 * @param style The style, for example for several lines.
		 * @return The control.
		 */
		HWND AddTextField(DWORD style = ES_AUTOHSCROLL);

		/**
		 * @brief Removes a control.
		 * @param control The control.
		 */
		void Remove(HWND control);

		/**
		 * @brief Calls a function for what a control reports with WM_COMMAND, such as EN_CHANGE.
		 * @param control The control.
		 * @param handler The function.
		 */
		void OnCommand(HWND control, std::function<void(UINT event)> handler);

		/**
		 * @brief Calls a function for what a control reports with WM_NOTIFY, such as LVN_ITEMCHANGED.
		 * @param control The control.
		 * @param handler The function.
		 */
		void OnNotify(HWND control, std::function<LRESULT(NMHDR& message)> handler);

		/**
		 * @brief Calls a function for each row that has to be drawn, if a control does not draw them itself.
		 * @param control The control.
		 * @param handler The function.
		 */
		void OnDraw(HWND control, std::function<void(const DRAWITEMSTRUCT& item)> handler);

		/**
		 * @brief Sees the keys before the controls do.
		 * @return True if it has used the key.
		 */
		virtual bool OnKey(HWND /*control*/, WPARAM /*key*/) { return false; }

	  protected:
		/** @brief Creates the controls of the panel. */
		virtual void OnCreate() {}

		/** @brief Moves the controls when the size of the panel has changed. */
		virtual void OnSize(int /*width*/, int /*height*/) {}

		/** @brief Moves the controls again, for example because one of them needs more room now. */
		void Rearrange();

		/**
		 * @brief Handles any other message of Windows.
		 * @return The answer, or nothing if Windows should do what it usually does.
		 */
		virtual std::optional<LRESULT> OnMessage(UINT /*message*/, WPARAM /*wParam*/, LPARAM /*lParam*/) { return std::nullopt; }
	};

	/**
	 * @brief Passes a message on to the control that it is for.
	 * @param main The window that is open.
	 * @param message The message of Windows.
	 */
	void HandleMessage(Panel& main, MSG& message);

	/** @brief A column of a table. */
	struct Column
	{
		std::wstring title;
		int width = 0;
		bool isStretched = false; // It gets the room that the others leave, but at least its width
	};

	/** @brief A row of a table. */
	struct Row
	{
		std::wstring key; // the row stays selected as long as there is one with this key
		std::vector<std::wstring> cells;
	};

	/** @brief A table. A click on the title of a column sorts it. */
	class List
	{
		HWND control_ = nullptr;
		std::vector<Column> columns_;
		int width_ = 0; // for which the columns were stretched
		std::vector<Row> rows_;
		std::wstring selected_;
		int sortColumn_ = 0;
		bool isDescending_ = false;
		bool isChanging_ = false;
		std::function<void()> onSelect_;
		std::function<void()> onDoubleClick_;

		/**
		 * @brief Handles what the table reports.
		 * @param message What has happened.
		 * @return What Windows gets as the answer.
		 */
		LRESULT Handle(NMHDR& message);

		/**
		 * @brief Sorts rows by the column that was clicked last.
		 * @param rows The rows.
		 */
		void Sort(std::vector<Row>& rows) const;

		/**
		 * @brief Marks the selected row in the control.
		 * @return False if there is no such row.
		 */
		bool ShowSelected() const;

	  public:
		/**
		 * @brief Creates the table.
		 * @param parent The panel that it is a part of.
		 * @param columns The columns.
		 */
		void Create(Panel& parent, const std::vector<Column>& columns);

		/**
		 * @brief Replaces the columns.
		 * @param columns The columns.
		 */
		void SetColumns(const std::vector<Column>& columns);

		/**
		 * @brief The control of the table.
		 * @return Its handle.
		 */
		HWND Handle() const { return control_; }

		/**
		 * @brief Moves the table, and stretches the column that gets the room that is left.
		 * @param x The left side in pixels.
		 * @param y The upper side in pixels.
		 * @param width The width.
		 * @param height The height.
		 */
		void Move(int x, int y, int width, int height);

		/**
		 * @brief Replaces the rows. What is selected and where the table is scrolled to stays, if possible.
		 * @param rows The rows.
		 */
		void SetRows(std::vector<Row> rows);

		/**
		 * @brief Selects the row with this key, or none.
		 * @param key The key.
		 */
		void Select(const std::wstring& key);

		/** @brief Selects the first row. */
		void SelectFirst();

		/**
		 * @brief Finds the selected row.
		 * @return The row, or null if none is selected.
		 */
		const Row* GetSelected() const;

		/**
		 * @brief Calls a function when another row is selected.
		 * @param handler The function.
		 */
		void OnSelect(std::function<void()> handler) { onSelect_ = std::move(handler); }

		/**
		 * @brief Calls a function for a double click on a row.
		 * @param handler The function.
		 */
		void OnDoubleClick(std::function<void()> handler) { onDoubleClick_ = std::move(handler); }
	};

	/** @brief A line of text. */
	struct Line
	{
		COLORREF color = 0;
		std::wstring text;
	};

	/** @brief Shows lines in different colors. The oldest ones disappear if there are too many. */
	class LineView
	{
		HWND control_ = nullptr;

		/**
		 * @brief Checks whether the newest lines are visible.
		 * @return True if that is the case.
		 */
		bool IsAtEnd() const;

	  public:
		/**
		 * @brief Creates the control.
		 * @param parent The panel that it is a part of.
		 * @param font The font.
		 * @param background The color behind the lines.
		 */
		void Create(Panel& parent, HFONT font, COLORREF background);

		/**
		 * @brief The control with the lines.
		 * @return Its handle.
		 */
		HWND Handle() const { return control_; }

		/**
		 * @brief Moves the control. If the newest lines are visible, they stay visible.
		 * @param x The left side in pixels.
		 * @param y The upper side in pixels.
		 * @param width The width.
		 * @param height The height.
		 */
		void Move(int x, int y, int width, int height) const;

		/**
		 * @brief Adds lines at the end, and removes the oldest ones if there are too many.
		 * @param lines The lines.
		 */
		void Append(const std::vector<Line>& lines) const;
	};

	/** @brief The field above a table to search in it. */
	class SearchField
	{
		HWND label_ = nullptr;
		HWND field_ = nullptr;

	  public:
		/**
		 * @brief Creates the field.
		 * @param parent The panel that it is a part of.
		 * @param onChange Is called each time that something is typed.
		 */
		void Create(Panel& parent, std::function<void()> onChange);

		/**
		 * @brief Places the field in the first row of the panel.
		 * @return Where the room next to it starts, in pixels.
		 */
		int Move() const;

		/**
		 * @brief Reads what was typed, for Search.
		 * @return The text.
		 */
		std::wstring Get() const { return GetText(field_); }
	};

	/** @brief A row of tabs, each with a panel of its own below it. */
	class Tabs
	{
		HWND control_ = nullptr;
		std::vector<Panel*> panels_;
		size_t current_ = 0;
		std::function<void(size_t index)> onShow_;

	  public:
		/**
		 * @brief Creates the row, still without tabs.
		 * @param parent The panel that it is a part of.
		 * @param onShow Is called with the number of a tab before it is shown.
		 */
		void Create(Panel& parent, std::function<void(size_t index)> onShow = nullptr);

		/**
		 * @brief Adds a tab, and creates the controls of its panel.
		 * @param title The text on the tab.
		 * @param panel The panel.
		 */
		void Add(const wchar_t* title, Panel& panel);

		/**
		 * @brief Shows the panel of a tab instead of the one before.
		 * @param index The number of the tab.
		 */
		void Show(size_t index);

		/**
		 * @brief Finds which tab is shown.
		 * @return The number of the tab.
		 */
		size_t GetIndex() const { return current_; }

		/**
		 * @brief Moves the row and the panels.
		 * @param area The place for both, in pixels.
		 */
		void Move(RECT area) const;

		/**
		 * @brief Lets the panel that is shown see a key before the controls do.
		 * @param control The control that would get it.
		 * @param key The key.
		 * @return True if the panel has used it.
		 */
		bool OnKey(HWND control, WPARAM key) const { return panels_[current_]->OnKey(control, key); }
	};
} // namespace Window
