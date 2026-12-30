#include "Window/Controls.hpp"

#include <Richedit.h>
#include <windowsx.h>

namespace Window
{
	constexpr auto PANEL_CLASS = L"FLHookPanel";

	/**
	 * @brief Finds the DLL that the window belongs to.
	 * @return FLHook itself.
	 */
	static HINSTANCE GetInstance()
	{
		return GetModuleHandleW(L"FLHook.dll");
	}

	/** @brief Makes a size larger if Windows is set to show everything larger. */
	int Scale(int size)
	{
		static const int dpi = [] {
			HDC screen = GetDC(nullptr);
			const int value = GetDeviceCaps(screen, LOGPIXELSY);
			ReleaseDC(nullptr, screen);
			return value;
		}();
		return MulDiv(size, dpi, 96);
	}

	/** @brief The font of Windows for texts. */
	HFONT GetFont()
	{
		static HFONT font = [] {
			NONCLIENTMETRICSW metrics {sizeof(metrics)};
			SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
			return CreateFontIndirectW(&metrics.lfMessageFont);
		}();
		return font;
	}

	/** @brief The font for titles. */
	HFONT GetTitleFont()
	{
		static HFONT font = [] {
			LOGFONTW description {};
			GetObjectW(GetFont(), sizeof(description), &description);
			description.lfWeight = FW_BOLD;
			return CreateFontIndirectW(&description);
		}();
		return font;
	}

	/** @brief The font for the console. */
	HFONT GetConsoleFont()
	{
		static HFONT font = [] {
			LOGFONTW description {};
			description.lfHeight = -Scale(13);
			description.lfWeight = FW_NORMAL;
			description.lfCharSet = DEFAULT_CHARSET;
			description.lfPitchAndFamily = FIXED_PITCH | FF_MODERN; // for another font of this kind if there is no Consolas
			wcscpy_s(description.lfFaceName, L"Consolas");
			return CreateFontIndirectW(&description);
		}();
		return font;
	}

	/** @brief Reads the text of a control. */
	std::wstring GetText(HWND control)
	{
		std::wstring text(GetWindowTextLengthW(control) + 1, L'\0');
		text.resize(GetWindowTextW(control, text.data(), static_cast<int>(text.size())));
		return text;
	}

	/** @brief Changes the text of a control. */
	void SetText(HWND control, const std::wstring& text)
	{
		// Setting the same text again would make it flicker
		if (GetText(control) != text)
			SetWindowTextW(control, text.c_str());
	}

	/** @brief Finds how high a control has to be to show all of its text. */
	int GetTextHeight(HWND control, int width)
	{
		const auto text = GetText(control);
		RECT area {0, 0, width, 0};
		HDC context = GetDC(control);
		HGDIOBJ oldFont = SelectObject(context, reinterpret_cast<HFONT>(SendMessageW(control, WM_GETFONT, 0, 0)));
		DrawTextW(context, text.c_str(), static_cast<int>(text.size()), &area, DT_CALCRECT | DT_WORDBREAK | DT_NOPREFIX);
		SelectObject(context, oldFont);
		ReleaseDC(control, context);
		return area.bottom;
	}

	/** @brief Reads a number that was entered. */
	std::optional<double> ReadNumber(const std::wstring& text)
	{
		wchar_t* end = nullptr;
		const double number = wcstod(text.c_str(), &end);
		return text.empty() || *end || !std::isfinite(number) ? std::nullopt : std::optional(number);
	}

	/** @brief Takes the text apart. */
	Search::Search(const std::wstring& text)
	{
		std::wstringstream stream(ToLower(text));
		for (std::wstring word; stream >> word;)
			words_.push_back(word);
	}

	/** @brief Checks whether something should be shown. */
	bool Search::Fits(const std::wstring& text) const
	{
		const auto lower = ToLower(text);
		return std::ranges::all_of(words_, [&lower](const auto& word) { return lower.find(word) != std::wstring::npos; });
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Panel
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Tells Windows about the class of our windows. */
	void Panel::RegisterClasses()
	{
		WNDCLASSEXW type {sizeof(type)};
		type.lpfnWndProc = Procedure;
		type.hInstance = GetInstance();
		type.hCursor = LoadCursor(nullptr, IDC_ARROW);
		type.hbrBackground = GetSysColorBrush(COLOR_BTNFACE);
		type.lpszClassName = PANEL_CLASS;
		RegisterClassExW(&type);
	}

	/** @brief Called by Windows for everything that happens to a panel. */
	LRESULT CALLBACK Panel::Procedure(HWND window, UINT message, WPARAM wParam, LPARAM lParam)
	{
		if (message == WM_NCCREATE)
		{
			auto* panel = static_cast<Panel*>(reinterpret_cast<CREATESTRUCTW*>(lParam)->lpCreateParams);
			panel->window_ = window;
			SetWindowLongPtrW(window, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(panel));
		}

		auto* panel = reinterpret_cast<Panel*>(GetWindowLongPtrW(window, GWLP_USERDATA));
		if (!panel)
			return DefWindowProcW(window, message, wParam, lParam);

		// An exception must not get to Windows, and a mistake in the window must not stop the server.
		TRY_HOOK
		{
			switch (message)
			{
				case WM_CREATE:
					panel->OnCreate();
					break;
				case WM_SIZE:
					if (wParam != SIZE_MINIMIZED)
						panel->OnSize(LOWORD(lParam), HIWORD(lParam));
					break;
				case WM_COMMAND:
					if (const auto handler = panel->commandHandlers_.find(reinterpret_cast<HWND>(lParam)); handler != panel->commandHandlers_.end())
					{
						const auto function = handler->second; // it may remove the control, and with it the handler
						function(HIWORD(wParam));
						return 0;
					}
					break;
				case WM_NOTIFY: {
					auto& notification = *reinterpret_cast<NMHDR*>(lParam);
					if (const auto handler = panel->notifyHandlers_.find(notification.hwndFrom); handler != panel->notifyHandlers_.end())
					{
						const auto function = handler->second;
						return function(notification);
					}
					break;
				}
				case WM_DRAWITEM: {
					const auto& item = *reinterpret_cast<const DRAWITEMSTRUCT*>(lParam);
					if (const auto handler = panel->drawHandlers_.find(item.hwndItem); handler != panel->drawHandlers_.end())
					{
						handler->second(item);
						return TRUE;
					}
					break;
				}
				case WM_NCDESTROY:
					SetWindowLongPtrW(window, GWLP_USERDATA, 0);
					panel->window_ = nullptr;
					break;
				default:;
			}

			if (const auto result = panel->OnMessage(message, wParam, lParam))
				return *result;
		}
		CATCH_HOOK({})

		return DefWindowProcW(window, message, wParam, lParam);
	}

	/** @brief Creates the window of the panel. */
	void Panel::Create(HWND parent, const wchar_t* title, DWORD style, DWORD exStyle, SIZE size)
	{
		const int position = style & WS_CHILD ? 0 : CW_USEDEFAULT;
		CreateWindowExW(exStyle, PANEL_CLASS, title, style, position, position, size.cx, size.cy, parent, nullptr, GetInstance(), this);
	}

	/** @brief Creates a control in this panel. */
	HWND Panel::Add(const wchar_t* type, const std::wstring& text, DWORD style, DWORD exStyle)
	{
		HWND control = CreateWindowExW(exStyle, type, text.c_str(), WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, window_, nullptr, GetInstance(), nullptr);
		SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(GetFont()), FALSE);
		return control;
	}

	/** @brief Creates a text that can't be changed. */
	HWND Panel::AddLabel(const std::wstring& text)
	{
		return Add(L"STATIC", text, SS_NOPREFIX);
	}

	/** @brief Creates a title. */
	HWND Panel::AddTitle(const std::wstring& text)
	{
		HWND title = AddLabel(text);
		SendMessageW(title, WM_SETFONT, reinterpret_cast<WPARAM>(GetTitleFont()), FALSE);
		return title;
	}

	/** @brief Creates a button. */
	HWND Panel::AddButton(const std::wstring& text, std::function<void()> onClick)
	{
		HWND button = Add(L"BUTTON", text, WS_TABSTOP | BS_PUSHBUTTON);
		OnCommand(button, [onClick = std::move(onClick)](UINT event) {
			if (event == BN_CLICKED)
				onClick();
		});
		return button;
	}

	/** @brief Creates a field for text. */
	HWND Panel::AddTextField(DWORD style)
	{
		return Add(L"EDIT", L"", WS_TABSTOP | style, WS_EX_CLIENTEDGE);
	}

	/** @brief Removes a control. */
	void Panel::Remove(HWND control)
	{
		commandHandlers_.erase(control);
		notifyHandlers_.erase(control);
		drawHandlers_.erase(control);
		DestroyWindow(control);
	}

	/** @brief Calls a function for what a control reports with WM_COMMAND, such as EN_CHANGE. */
	void Panel::OnCommand(HWND control, std::function<void(UINT event)> handler)
	{
		commandHandlers_[control] = std::move(handler);
	}

	/** @brief Calls a function for what a control reports with WM_NOTIFY, such as LVN_ITEMCHANGED. */
	void Panel::OnNotify(HWND control, std::function<LRESULT(NMHDR& message)> handler)
	{
		notifyHandlers_[control] = std::move(handler);
	}

	/** @brief Calls a function for each row that has to be drawn, if a control does not draw them itself. */
	void Panel::OnDraw(HWND control, std::function<void(const DRAWITEMSTRUCT& item)> handler)
	{
		drawHandlers_[control] = std::move(handler);
	}

	/** @brief Moves the controls again. */
	void Panel::Rearrange()
	{
		RECT area {};
		GetClientRect(window_, &area);
		OnSize(area.right, area.bottom);
	}

	/**
	 * @brief Checks whether a control is of a class.
	 * @param window The control.
	 * @param type The name of the class.
	 * @return True if that is the case.
	 */
	static bool HasClass(HWND window, const wchar_t* type)
	{
		wchar_t name[32] {};
		GetClassNameW(window, name, static_cast<int>(std::size(name)));
		return _wcsicmp(name, type) == 0;
	}

	/**
	 * @brief Sends the mouse wheel to what the mouse is over. Windows sends it to what was clicked last, where it could change a value without being
	 * noticed.
	 * @param message The message of Windows.
	 */
	static void SendWheelToMouse(MSG& message)
	{
		HWND target = WindowFromPoint({GET_X_LPARAM(message.lParam), GET_Y_LPARAM(message.lParam)});
		if (!target || GetWindowThreadProcessId(target, nullptr) != GetCurrentThreadId())
			return;

		if (HasClass(GetParent(target), L"ComboBox"))
			target = GetParent(target);
		if (HasClass(target, L"ComboBox") && !SendMessageW(target, CB_GETDROPPEDSTATE, 0, 0))
			target = GetParent(target);
		message.hwnd = target;
	}

	/** @brief Passes a message on to the control that it is for. */
	void HandleMessage(Panel& main, MSG& message)
	{
		if (message.message == WM_KEYDOWN && main.OnKey(message.hwnd, message.wParam))
			return;
		if (message.message == WM_MOUSEWHEEL)
			SendWheelToMouse(message);
		if (IsDialogMessageW(main.Handle(), &message)) // the Tab key goes to the next control
		{
			if (message.message == WM_KEYDOWN && message.wParam == VK_TAB)
			{
				for (HWND control = GetFocus(); control && control != main.Handle(); control = GetParent(control))
					SendMessageW(GetParent(control), SHOW_CONTROL, 0, reinterpret_cast<LPARAM>(control));
			}
			return;
		}
		TranslateMessage(&message);
		DispatchMessageW(&message);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// List
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Compares two cells of a table. Numbers are compared by their value, so 9 comes before 10.
	 * @param left The first text.
	 * @param right The second text.
	 * @return True if the first one comes before the second one.
	 */
	static bool IsBefore(const std::wstring& left, const std::wstring& right)
	{
		const auto read = [](std::wstring text) {
			std::erase(text, L','); // of ToMoneyStr
			return ReadNumber(text);
		};
		const auto leftNumber = read(left);
		const auto rightNumber = read(right);
		if (leftNumber && rightNumber)
			return *leftNumber < *rightNumber;
		return _wcsicmp(left.c_str(), right.c_str()) < 0;
	}

	/** @brief Creates the table. */
	void List::Create(Panel& parent, const std::vector<Column>& columns)
	{
		// LVS_OWNERDATA: the control does not keep the rows, but asks for those that it shows
		control_ = parent.Add(WC_LISTVIEWW, L"", WS_TABSTOP | LVS_REPORT | LVS_OWNERDATA | LVS_SINGLESEL | LVS_SHOWSELALWAYS, WS_EX_CLIENTEDGE);
		SendMessageW(control_, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
		SetColumns(columns);
		parent.OnNotify(control_, [this](NMHDR& message) { return Handle(message); });
	}

	/** @brief Replaces the columns. */
	void List::SetColumns(const std::vector<Column>& columns)
	{
		while (SendMessageW(control_, LVM_DELETECOLUMN, 0, 0))
		{
		}
		for (size_t i = 0; i < columns.size(); i++)
		{
			LVCOLUMNW column {LVCF_TEXT | LVCF_WIDTH};
			column.pszText = const_cast<wchar_t*>(columns[i].title.c_str());
			column.cx = Scale(columns[i].width);
			SendMessageW(control_, LVM_INSERTCOLUMNW, i, reinterpret_cast<LPARAM>(&column));
		}
		columns_ = columns;
		width_ = 0;
		sortColumn_ = 0;
		isDescending_ = false;
	}

	/** @brief Moves the table, and stretches the column that gets the room that is left. */
	void List::Move(int x, int y, int width, int height)
	{
		MoveWindow(control_, x, y, width, height, TRUE);
		const auto stretched = std::ranges::find(columns_, true, &Column::isStretched);
		if (width == width_ || stretched == columns_.end())
			return;

		width_ = width; // so that it is only done again if the size changes, because admins can change the columns too
		int left = width - GetSystemMetrics(SM_CXVSCROLL) - 2 * GetSystemMetrics(SM_CXEDGE);
		for (const auto& column : columns_)
			left -= column.isStretched ? 0 : Scale(column.width);
		SendMessageW(control_, LVM_SETCOLUMNWIDTH, stretched - columns_.begin(), std::max(left, Scale(stretched->width)));
	}

	/** @brief Handles what the table reports. */
	LRESULT List::Handle(NMHDR& message)
	{
		switch (message.code)
		{
			case LVN_GETDISPINFOW: {
				auto& item = reinterpret_cast<NMLVDISPINFOW&>(message).item;
				if (item.mask & LVIF_TEXT && static_cast<size_t>(item.iItem) < rows_.size())
				{
					const auto& cells = rows_[item.iItem].cells;
					wcsncpy_s(item.pszText, item.cchTextMax, static_cast<size_t>(item.iSubItem) < cells.size() ? cells[item.iSubItem].c_str() : L"", _TRUNCATE);
				}
				return 0;
			}
			case LVN_ITEMCHANGED:
			case LVN_ODSTATECHANGED: {
				if (isChanging_)
					return 0;
				const auto index = static_cast<size_t>(SendMessageW(control_, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_SELECTED));
				const auto key = index < rows_.size() ? rows_[index].key : L"";
				if (key == selected_)
					return 0;
				selected_ = key;
				if (onSelect_)
					onSelect_();
				return 0;
			}
			case LVN_COLUMNCLICK: {
				const int column = reinterpret_cast<NMLISTVIEW&>(message).iSubItem;
				isDescending_ = column == sortColumn_ && !isDescending_;
				sortColumn_ = column;
				SetRows(rows_);
				return 0;
			}
			case NM_DBLCLK:
				if (onDoubleClick_ && GetSelected())
					onDoubleClick_();
				return 0;
			default:
				return 0;
		}
	}

	/** @brief Sorts rows by the column that was clicked last. */
	void List::Sort(std::vector<Row>& rows) const
	{
		std::ranges::stable_sort(rows, [this](const Row& left, const Row& right) {
			const auto& first = isDescending_ ? right : left;
			const auto& second = isDescending_ ? left : right;
			return IsBefore(first.cells[sortColumn_], second.cells[sortColumn_]);
		});
	}

	/** @brief Replaces the rows. */
	void List::SetRows(std::vector<Row> rows)
	{
		Sort(rows);
		const bool isSame =
		    std::ranges::equal(rows, rows_, [](const Row& left, const Row& right) { return left.key == right.key && left.cells == right.cells; });
		if (isSame)
			return;

		// The control only knows the number of the selected row, which can have become that of another one
		isChanging_ = true;
		rows_ = std::move(rows);
		SendMessageW(control_, LVM_SETITEMCOUNT, rows_.size(), LVSICF_NOSCROLL);
		const bool isThere = ShowSelected();
		isChanging_ = false;
		InvalidateRect(control_, nullptr, FALSE);

		if (!isThere && !selected_.empty())
		{
			selected_.clear();
			if (onSelect_)
				onSelect_();
		}
	}

	/** @brief Marks the selected row in the control. */
	bool List::ShowSelected() const
	{
		LVITEMW state {};
		state.stateMask = LVIS_SELECTED | LVIS_FOCUSED;
		SendMessageW(control_, LVM_SETITEMSTATE, static_cast<WPARAM>(-1), reinterpret_cast<LPARAM>(&state));
		const auto selected = std::ranges::find(rows_, selected_, &Row::key);
		if (selected == rows_.end())
			return false;

		state.state = LVIS_SELECTED | LVIS_FOCUSED;
		SendMessageW(control_, LVM_SETITEMSTATE, selected - rows_.begin(), reinterpret_cast<LPARAM>(&state));
		return true;
	}

	/** @brief Selects the row with this key, or none. */
	void List::Select(const std::wstring& key)
	{
		selected_ = key;
		isChanging_ = true;
		if (ShowSelected())
			SendMessageW(control_, LVM_ENSUREVISIBLE, SendMessageW(control_, LVM_GETNEXTITEM, static_cast<WPARAM>(-1), LVNI_SELECTED), FALSE);
		isChanging_ = false;
	}

	/** @brief Selects the first row. */
	void List::SelectFirst()
	{
		Select(rows_.empty() ? L"" : rows_.front().key);
	}

	/** @brief Finds the selected row. */
	const Row* List::GetSelected() const
	{
		const auto selected = std::ranges::find(rows_, selected_, &Row::key);
		return selected == rows_.end() || selected_.empty() ? nullptr : &*selected;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// LineView
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Creates the control. */
	void LineView::Create(Panel& parent, HFONT font, COLORREF background)
	{
		// The control does not exist without this DLL
		static HMODULE library = LoadLibraryW(L"Riched20.dll");
		if (!library)
			throw std::runtime_error("Riched20.dll is missing");

		control_ =
		    parent.Add(RICHEDIT_CLASSW, L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_DISABLENOSCROLL, WS_EX_CLIENTEDGE);
		SendMessageW(control_, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
		SendMessageW(control_, EM_SETBKGNDCOLOR, 0, static_cast<LPARAM>(background));
		SendMessageW(control_, EM_EXLIMITTEXT, 0, 0x2000000);
	}

	/** @brief Checks whether the newest lines are visible. */
	bool LineView::IsAtEnd() const
	{
		SCROLLINFO scroll {sizeof(scroll), SIF_ALL};
		GetScrollInfo(control_, SB_VERT, &scroll);
		return scroll.nPos + static_cast<int>(scroll.nPage) >= scroll.nMax - Scale(ROW);
	}

	/** @brief Moves the control. */
	void LineView::Move(int x, int y, int width, int height) const
	{
		const bool atEnd = IsAtEnd();
		MoveWindow(control_, x, y, width, height, TRUE);
		// Without this, the control only notices its new size when it paints, and scrolls as if it still had the old one
		SendMessageW(control_, EM_SETRECT, 0, 0);
		if (atEnd)
			SendMessageW(control_, WM_VSCROLL, SB_BOTTOM, 0);
	}

	/** @brief Adds lines at the end, and removes the oldest ones if there are too many. */
	void LineView::Append(const std::vector<Line>& lines) const
	{
		constexpr int MOST_LINES = 4000;

		const bool atEnd = IsAtEnd();

		// Whoever reads or copies older lines should be able to go on with it
		CHARRANGE selection {};
		POINT position {};
		SendMessageW(control_, EM_EXGETSEL, 0, reinterpret_cast<LPARAM>(&selection));
		SendMessageW(control_, EM_GETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&position));
		SendMessageW(control_, WM_SETREDRAW, FALSE, 0);

		CHARFORMATW format {sizeof(format), CFM_COLOR};
		auto line = lines.end() - std::min<ptrdiff_t>(lines.size(), MOST_LINES);
		while (line != lines.end())
		{
			// Adding text takes the control long, so lines of the same color are added together
			format.crTextColor = line->color;
			std::wstring text;
			for (; line != lines.end() && line->color == format.crTextColor; ++line)
				text += line->text + L"\n";

			constexpr CHARRANGE END {0x7FFFFFFF, 0x7FFFFFFF};
			SendMessageW(control_, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&END));
			SendMessageW(control_, EM_SETCHARFORMAT, SCF_SELECTION, reinterpret_cast<LPARAM>(&format));
			SendMessageW(control_, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(text.c_str()));
		}

		if (SendMessageW(control_, EM_GETLINECOUNT, 0, 0) > MOST_LINES)
		{
			const CHARRANGE oldest {0, static_cast<LONG>(SendMessageW(control_, EM_LINEINDEX, MOST_LINES / 4, 0))};
			SendMessageW(control_, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&oldest));
			SendMessageW(control_, EM_REPLACESEL, FALSE, reinterpret_cast<LPARAM>(L""));
			selection.cpMin = std::max(0L, selection.cpMin - oldest.cpMax);
			selection.cpMax = std::max(0L, selection.cpMax - oldest.cpMax);
		}

		SendMessageW(control_, EM_EXSETSEL, 0, reinterpret_cast<LPARAM>(&selection));
		SendMessageW(control_, EM_SETSCROLLPOS, 0, reinterpret_cast<LPARAM>(&position));
		SendMessageW(control_, WM_SETREDRAW, TRUE, 0);
		if (atEnd)
			SendMessageW(control_, WM_VSCROLL, SB_BOTTOM, 0);
		InvalidateRect(control_, nullptr, TRUE);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// SearchField
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Creates the field. */
	void SearchField::Create(Panel& parent, std::function<void()> onChange)
	{
		label_ = parent.AddLabel(L"Search");
		field_ = parent.AddTextField();
		parent.OnCommand(field_, [onChange = std::move(onChange)](UINT event) {
			if (event == EN_CHANGE)
				onChange();
		});
	}

	/** @brief Places the field in the first row of the panel. */
	int SearchField::Move() const
	{
		const int label = Scale(50);
		const int field = Scale(300);
		MoveWindow(label_, 0, Scale(4), label, Scale(ROW), TRUE);
		MoveWindow(field_, label, 0, field, Scale(ROW), TRUE);
		return label + field + Scale(GAP);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Tabs
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Creates the row, still without tabs. */
	void Tabs::Create(Panel& parent, std::function<void(size_t index)> onShow)
	{
		onShow_ = std::move(onShow);
		control_ = parent.Add(WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS);
		parent.OnNotify(control_, [this](const NMHDR& message) {
			if (message.code == TCN_SELCHANGE)
				Show(SendMessageW(control_, TCM_GETCURSEL, 0, 0));
			return 0;
		});
	}

	/** @brief Adds a tab, and creates the controls of its panel. */
	void Tabs::Add(const wchar_t* title, Panel& panel)
	{
		TCITEMW tab {TCIF_TEXT};
		tab.pszText = const_cast<wchar_t*>(title);
		SendMessageW(control_, TCM_INSERTITEMW, panels_.size(), reinterpret_cast<LPARAM>(&tab));
		panel.Create(GetParent(control_));
		panels_.push_back(&panel);
	}

	/** @brief Shows the panel of a tab instead of the one before. */
	void Tabs::Show(size_t index)
	{
		if (index >= panels_.size())
			return;

		current_ = index;
		if (onShow_)
			onShow_(index);
		for (size_t i = 0; i < panels_.size(); i++)
			ShowWindow(panels_[i]->Handle(), i == index ? SW_SHOW : SW_HIDE);
		SetWindowPos(panels_[index]->Handle(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
	}

	/** @brief Moves the row and the panels. */
	void Tabs::Move(RECT area) const
	{
		MoveWindow(control_, area.left, area.top, area.right - area.left, area.bottom - area.top, TRUE);
		SendMessageW(control_, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&area));
		InflateRect(&area, -Scale(GAP) / 2, -Scale(GAP) / 2);
		for (const auto* panel : panels_)
			MoveWindow(panel->Handle(), area.left, area.top, area.right - area.left, area.bottom - area.top, TRUE);
	}
} // namespace Window
