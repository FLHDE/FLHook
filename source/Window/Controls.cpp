#include "Window/Controls.hpp"

#include <richedit.h>

namespace Window
{
	constexpr auto PANEL_CLASS = L"FLHookPanel";

	static HINSTANCE GetInstance()
	{
		return GetModuleHandleW(L"FLHook.dll");
	}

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

	HFONT GetFont()
	{
		static HFONT font = [] {
			NONCLIENTMETRICSW metrics {sizeof(metrics)};
			SystemParametersInfoW(SPI_GETNONCLIENTMETRICS, sizeof(metrics), &metrics, 0);
			return CreateFontIndirectW(&metrics.lfMessageFont);
		}();
		return font;
	}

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

	int GetTextWidth(const std::wstring& text)
	{
		HDC screen = GetDC(nullptr);
		HGDIOBJ previous = SelectObject(screen, GetFont());
		SIZE size {};
		GetTextExtentPoint32W(screen, text.c_str(), static_cast<int>(text.size()), &size);
		SelectObject(screen, previous);
		ReleaseDC(nullptr, screen);
		return size.cx;
	}

	std::wstring GetText(HWND control)
	{
		std::wstring text(GetWindowTextLengthW(control) + 1, L'\0');
		text.resize(GetWindowTextW(control, text.data(), static_cast<int>(text.size())));
		return text;
	}

	void SetText(HWND control, const std::wstring& text)
	{
		// Setting the same text again would make it flicker
		if (GetText(control) != text)
			SetWindowTextW(control, text.c_str());
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Panel
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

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

	void Panel::Create(HWND parent, const wchar_t* title, DWORD style, DWORD exStyle, SIZE size)
	{
		const int position = style & WS_CHILD ? 0 : CW_USEDEFAULT;
		CreateWindowExW(exStyle, PANEL_CLASS, title, style, position, position, size.cx, size.cy, parent, nullptr, GetInstance(), this);
	}

	HWND Panel::Add(const wchar_t* type, const std::wstring& text, DWORD style, DWORD exStyle)
	{
		HWND control = CreateWindowExW(exStyle, type, text.c_str(), WS_CHILD | WS_VISIBLE | style, 0, 0, 0, 0, window_, nullptr, GetInstance(), nullptr);
		SendMessageW(control, WM_SETFONT, reinterpret_cast<WPARAM>(GetFont()), FALSE);
		return control;
	}

	HWND Panel::AddLabel(const std::wstring& text)
	{
		return Add(L"STATIC", text, SS_NOPREFIX);
	}

	HWND Panel::AddButton(const std::wstring& text, std::function<void()> onClick)
	{
		HWND button = Add(L"BUTTON", text, WS_TABSTOP | BS_PUSHBUTTON);
		OnCommand(button, [onClick = std::move(onClick)](UINT event) {
			if (event == BN_CLICKED)
				onClick();
		});
		return button;
	}

	HWND Panel::AddTextField(DWORD style)
	{
		return Add(L"EDIT", L"", WS_TABSTOP | style, WS_EX_CLIENTEDGE);
	}

	void Panel::Remove(HWND control)
	{
		commandHandlers_.erase(control);
		notifyHandlers_.erase(control);
		DestroyWindow(control);
	}

	void Panel::OnCommand(HWND control, std::function<void(UINT event)> handler)
	{
		commandHandlers_[control] = std::move(handler);
	}

	void Panel::OnNotify(HWND control, std::function<LRESULT(NMHDR& message)> handler)
	{
		notifyHandlers_[control] = std::move(handler);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// LineView
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	void LineView::Create(Panel& parent, HFONT font, COLORREF background)
	{
		// The control does not exist without this DLL
		static HMODULE library = LoadLibraryW(L"Riched20.dll");
		if (!library)
			throw std::runtime_error("Riched20.dll is missing");

		control_ = parent.Add(RICHEDIT_CLASSW, L"", WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_READONLY | ES_AUTOVSCROLL | ES_DISABLENOSCROLL, WS_EX_CLIENTEDGE);
		SendMessageW(control_, WM_SETFONT, reinterpret_cast<WPARAM>(font), FALSE);
		SendMessageW(control_, EM_SETBKGNDCOLOR, 0, static_cast<LPARAM>(background));
		SendMessageW(control_, EM_EXLIMITTEXT, 0, 0x2000000);
	}

	void LineView::Append(const std::vector<Line>& lines) const
	{
		constexpr int MOST_LINES = 4000;

		SCROLLINFO scroll {sizeof(scroll), SIF_ALL};
		GetScrollInfo(control_, SB_VERT, &scroll);
		const bool atEnd = scroll.nPos + static_cast<int>(scroll.nPage) >= scroll.nMax - Scale(ROW);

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
} // namespace Window
