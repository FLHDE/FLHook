#include "Window/Popup.hpp"
#include "Admin/AdminConsole.hpp"

namespace Window
{
	constexpr UINT SHOW_ANSWERS = WM_APP + 1;

	/** @brief Creates the button for what the window is there for, and one to cancel. */
	void Popup::AddButtons(const std::wstring& text, std::function<void()> onClick)
	{
		action_ = AddButton(text, std::move(onClick));
		cancel_ = AddButton(L"Cancel", [this] { Finish(); });
	}

	/** @brief Moves these buttons to the lower right corner. */
	int Popup::MoveButtons(int width, int height) const
	{
		const int gap = Scale(GAP);
		const int row = Scale(ROW);
		const int button = Scale(100);
		const int left = width - 2 * (button + gap);
		MoveWindow(action_, left, height - row - gap, button, row, TRUE);
		MoveWindow(cancel_, left + button + gap, height - row - gap, button, row, TRUE);
		return left;
	}

	/** @brief Asks the server for something, without waiting for the answer. */
	void Popup::AskServer(std::function<std::function<void()>()> question) const
	{
		AdminConsole::RunLater([question = std::move(question), answers = answers_, window = Handle()] {
			auto answer = question();
			{
				const std::scoped_lock guard(answers->lock);
				answers->functions.push_back(std::move(answer));
			}
			PostMessageW(window, SHOW_ANSWERS, 0, 0);
		});
	}

	/** @brief Handles any other message of Windows. */
	std::optional<LRESULT> Popup::OnMessage(UINT message, WPARAM /*wParam*/, LPARAM /*lParam*/)
	{
		if (message == WM_CLOSE)
		{
			Finish();
			return 0;
		}
		if (message != SHOW_ANSWERS)
			return std::nullopt;

		std::vector<std::function<void()>> functions;
		{
			const std::scoped_lock guard(answers_->lock);
			functions.swap(answers_->functions);
		}
		for (const auto& show : functions)
			show();
		return 0;
	}

	/** @brief Sees the keys before the controls do. */
	bool Popup::OnKey(HWND /*control*/, WPARAM key)
	{
		if (key != VK_ESCAPE)
			return false;
		Finish();
		return true;
	}

	/** @brief Shows the window until it is closed. */
	void Popup::Run(HWND parent, const std::wstring& title, SIZE size)
	{
		HWND other = GetAncestor(parent, GA_ROOT);
		Create(
		    other, title.c_str(), WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT, {Scale(size.cx), Scale(size.cy)});
		RECT area {};
		GetWindowRect(other, &area);
		SetWindowPos(Handle(), nullptr, area.left + Scale(100), area.top + Scale(80), 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_SHOWWINDOW);
		EnableWindow(other, FALSE);

		MSG message {};
		while (isOpen_ && Handle())
		{
			if (GetMessageW(&message, nullptr, 0, 0) <= 0)
			{
				PostQuitMessage(0); // the main window closes, so its loop has to end too
				return;
			}
			HandleMessage(*this, message);
		}

		// The other window has to be usable before this one disappears, otherwise Windows activates that of another program
		EnableWindow(other, TRUE);
		DestroyWindow(Handle());
	}
} // namespace Window
