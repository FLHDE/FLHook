#pragma once
#include "Global.hpp"

#include <commctrl.h>

#include <functional>
#include <map>
#include <optional>

// What the window is made of. These are the standard controls of Windows, which FLServer uses too, so they also work in Wine.
namespace Window
{
	//! All sizes are for a normal screen. This makes them larger if Windows is set to show everything larger.
	int Scale(int size);

	constexpr int GAP = 8;
	constexpr int ROW = 24; // the height of a button or of a text field

	HFONT GetFont();
	HFONT GetTitleFont();
	HFONT GetConsoleFont();

	std::wstring GetText(HWND control);
	void SetText(HWND control, const std::wstring& text);
	//! How high the control has to be to show all of its text
	int GetTextHeight(HWND control, int width);

	//! Is sent to the parents of a control if someone has got there with the Tab key. lParam is the control.
	constexpr UINT SHOW_CONTROL = WM_APP + 100;

	//! A window that contains controls, and gets their messages.
	class Panel
	{
		HWND window_ = nullptr;
		std::map<HWND, std::function<void(UINT event)>> commandHandlers_;
		std::map<HWND, std::function<LRESULT(NMHDR& message)>> notifyHandlers_;

		static LRESULT CALLBACK Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam);

	  public:
		Panel() = default;
		virtual ~Panel() = default;
		Panel(const Panel&) = delete;
		Panel& operator=(const Panel&) = delete;

		static void RegisterClasses();

		void Create(HWND parent, const wchar_t* title = L"", DWORD style = WS_CHILD | WS_CLIPCHILDREN, DWORD exStyle = WS_EX_CONTROLPARENT, SIZE size = {});
		HWND Handle() const { return window_; }

		HWND Add(const wchar_t* type, const std::wstring& text, DWORD style, DWORD exStyle = 0);
		HWND AddLabel(const std::wstring& text);
		HWND AddTitle(const std::wstring& text);
		HWND AddButton(const std::wstring& text, std::function<void()> onClick);
		HWND AddTextField(DWORD style = ES_AUTOHSCROLL);
		void Remove(HWND control);

		//! For what the control reports with WM_COMMAND, such as EN_CHANGE
		void OnCommand(HWND control, std::function<void(UINT event)> handler);
		//! For what the control reports with WM_NOTIFY, such as LVN_ITEMCHANGED
		void OnNotify(HWND control, std::function<LRESULT(NMHDR& message)> handler);

		//! Sees the keys before the controls do. Returns whether it has used the key.
		virtual bool OnKey(HWND /*control*/, WPARAM /*key*/) { return false; }

	  protected:
		virtual void OnCreate() {}
		virtual void OnSize(int /*width*/, int /*height*/) {}
		//! Returns nothing if Windows should do what it usually does.
		virtual std::optional<LRESULT> OnMessage(UINT /*message*/, WPARAM /*wParam*/, LPARAM /*lParam*/) { return std::nullopt; }
	};

	//! Passes a message on to the control that it is for.
	void HandleMessage(Panel& main, MSG& message);

	struct Column
	{
		std::wstring title;
		int width = 0;
	};

	struct Row
	{
		std::wstring key; // the row stays selected as long as there is one with this key
		std::vector<std::wstring> cells;
	};

	//! A table. A click on the title of a column sorts it.
	class List
	{
		HWND control_ = nullptr;
		std::vector<Row> rows_;
		std::wstring selected_;
		int sortColumn_ = 0;
		bool isDescending_ = false;
		bool isChanging_ = false;
		std::function<void()> onSelect_;
		std::function<void()> onDoubleClick_;

		LRESULT Handle(NMHDR& message);
		void Sort(std::vector<Row>& rows) const;
		bool ShowSelected() const;

	  public:
		void Create(Panel& parent, const std::vector<Column>& columns);
		void SetColumns(const std::vector<Column>& columns);
		HWND Handle() const { return control_; }
		void SetRows(std::vector<Row> rows);
		//! Selects the row with this key, or none.
		void Select(const std::wstring& key);
		void SelectFirst();
		//! Returns nothing if no row is selected.
		const Row* GetSelected() const;
		void OnSelect(std::function<void()> handler) { onSelect_ = std::move(handler); }
		void OnDoubleClick(std::function<void()> handler) { onDoubleClick_ = std::move(handler); }
	};

	struct Line
	{
		COLORREF color = 0;
		std::wstring text;
	};

	//! Shows lines in different colors. The oldest ones disappear if there are too many.
	class LineView
	{
		HWND control_ = nullptr;

	  public:
		void Create(Panel& parent, HFONT font, COLORREF background);
		HWND Handle() const { return control_; }
		void Append(const std::vector<Line>& lines) const;
	};
} // namespace Window
