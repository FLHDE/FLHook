#include "Window/Window.hpp"
#include "Admin/AdminConsole.hpp"
#include "Window/Controls.hpp"
#include "Window/Pages.hpp"
#include "Window/Snapshot.hpp"

#include <atomic>
#include <mutex>
#include <windowsx.h>

namespace Window
{
	constexpr UINT SHOW_LINES = WM_APP + 1;
	constexpr UINT SHOW_SNAPSHOT = WM_APP + 2;
	constexpr UINT SHOW_CHAT = WM_APP + 3;
	constexpr UINT CLOSE = WM_APP + 4;

	static HANDLE thread = nullptr;
	static std::atomic<HWND> window = nullptr;

	// What the other threads have left for the window
	static std::mutex lock;
	static std::vector<Line> newLines;
	static std::vector<ChatMessage> newMessages;
	static std::shared_ptr<const Snapshot> newSnapshot;

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The window. All of this runs on its own thread.
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	static std::shared_ptr<const Snapshot> currentSnapshot = std::make_shared<Snapshot>();

	/** @brief The newest copy of what is shown about the server. */
	const Snapshot& GetSnapshot()
	{
		return *currentSnapshot;
	}

	/**
	 * @brief Takes what the other threads have left there.
	 * @param value Where they have left it. It is empty after that.
	 * @return What was there.
	 */
	template<typename T>
	static T Take(T& value)
	{
		T result;
		const std::scoped_lock guard(lock);
		std::swap(result, value);
		return result;
	}

	/** @brief The console: what FLHook writes, and a line to type commands. */
	class ConsolePanel final : public Panel
	{
		LineView lines_;
		HWND input_ = nullptr;
		HWND run_ = nullptr;
		std::vector<std::wstring> history_;
		size_t historyPosition_ = 0;

		/** @brief Runs the command that was entered. */
		void Run()
		{
			const auto command = Trim(GetText(input_));
			if (command.empty())
				return;

			AdminConsole::Execute(command);
			SetText(input_, L"");
			if (history_.empty() || history_.back() != command)
				history_.push_back(command);
			historyPosition_ = history_.size();
		}

		/**
		 * @brief Shows a command that was entered before.
		 * @param position The number of the command.
		 */
		void ShowFromHistory(size_t position)
		{
			historyPosition_ = std::min(position, history_.size());
			SetText(input_, historyPosition_ < history_.size() ? history_[historyPosition_] : L"");
			SendMessageW(input_, EM_SETSEL, 0x7FFF, 0x7FFF);
		}

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			lines_.Create(*this, GetConsoleFont(), RGB(12, 12, 12));
			input_ = AddTextField();
			SendMessageW(input_, WM_SETFONT, reinterpret_cast<WPARAM>(GetConsoleFont()), FALSE);
			run_ = AddButton(L"Run", [this] { Run(); });
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int row = Scale(ROW);
			const int gap = Scale(GAP);
			const int button = Scale(80);
			lines_.Move(0, 0, width, height - row - gap / 2);
			MoveWindow(input_, 0, height - row, width - button - gap / 2, row, TRUE);
			MoveWindow(run_, width - button, height - row, button, row, TRUE);
		}

	  public:
		/**
		 * @brief Adds lines to the console.
		 * @param lines The lines.
		 */
		void Show(const std::vector<Line>& lines) const { lines_.Append(lines); }

		/** @brief Lets the admin type a command. */
		void Focus() const { SetFocus(input_); }

		/** @brief Sees the keys before the controls do. */
		bool OnKey(HWND control, WPARAM key) override
		{
			if (control != input_)
				return false;

			if (key == VK_RETURN)
				Run();
			else if (key == VK_UP && historyPosition_ > 0)
				ShowFromHistory(historyPosition_ - 1);
			else if (key == VK_DOWN)
				ShowFromHistory(historyPosition_ + 1);
			else
				return key == VK_UP;
			return true;
		}
	};

	/**
	 * @brief Describes how long the server has been running.
	 * @param seconds The time in seconds.
	 * @return For example "3 h 20 min".
	 */
	static std::wstring GetUptime(uint seconds)
	{
		const uint minutes = seconds / 60;
		const uint hours = minutes / 60;
		if (hours >= 24)
			return std::format(L"{} d {} h", hours / 24, hours % 24);
		if (hours > 0)
			return std::format(L"{} h {} min", hours, minutes % 60);
		return std::format(L"{} min", minutes);
	}

	/** @brief Writes how much time is left. */
	std::wstring GetTimeLeft(uint seconds)
	{
		return std::format(L"{}:{:02}", seconds / 60, seconds % 60);
	}

	/** @brief The window with the tabs and the console. */
	class MainWindow final : public Panel
	{
		HWND status_ = nullptr;
		HWND tabs_ = nullptr;
		std::vector<std::unique_ptr<Page>> pages_;
		size_t current_ = 0;
		ConsolePanel console_;
		double consoleShare_ = 0.35; // of the height
		int borderTop_ = 0;          // where the gap between the pages and the console starts
		int grabbedAt_ = 0;          // how far below that the mouse has grabbed it

		/** @brief Creates the controls of the panel. */
		void OnCreate() override
		{
			status_ = AddLabel(L"The server is starting...");
			tabs_ = Add(WC_TABCONTROLW, L"", WS_TABSTOP | WS_CLIPSIBLINGS);
			OnNotify(tabs_, [this](const NMHDR& message) {
				if (message.code == TCN_SELCHANGE)
					ShowPage(SendMessageW(tabs_, TCM_GETCURSEL, 0, 0));
				return 0;
			});

			pages_.push_back(CreatePlayersPage());
			pages_.push_back(CreateCharactersPage());
			pages_.push_back(CreateChatPage());
			pages_.push_back(CreatePluginsPage());
			pages_.push_back(CreateSettingsPage());
			pages_.push_back(CreateCommandsPage());
			pages_.push_back(CreateServerPage());
			for (size_t i = 0; i < pages_.size(); i++)
			{
				TCITEMW tab {TCIF_TEXT};
				tab.pszText = const_cast<wchar_t*>(pages_[i]->GetTitle());
				SendMessageW(tabs_, TCM_INSERTITEMW, i, reinterpret_cast<LPARAM>(&tab));
				pages_[i]->Create(Handle());
			}

			console_.Create(Handle());
			ShowWindow(console_.Handle(), SW_SHOW);
			ShowPage(0);
		}

		/**
		 * @brief Shows another page.
		 * @param index The number of the page.
		 */
		void ShowPage(size_t index)
		{
			if (index >= pages_.size())
				return;

			current_ = index;
			pages_[index]->Refresh();
			for (size_t i = 0; i < pages_.size(); i++)
				ShowWindow(pages_[i]->Handle(), i == index ? SW_SHOW : SW_HIDE);
			SetWindowPos(pages_[index]->Handle(), HWND_TOP, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
		}

		/** @brief Moves the controls when the size of the panel has changed. */
		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			const int top = row + gap / 2;
			const int most = height - top - Scale(330); // so that the pages can still show some rows of a table above a form
			const int console = std::clamp(static_cast<int>(std::lround(height * consoleShare_)), Scale(80), std::max(most, Scale(80)));
			const int tabs = height - top - console - 2 * gap;
			borderTop_ = top + tabs;

			MoveWindow(status_, gap, gap, width - 2 * gap, row - gap, TRUE);
			MoveWindow(tabs_, gap, top, width - 2 * gap, tabs, TRUE);
			MoveWindow(console_.Handle(), gap, top + tabs + gap, width - 2 * gap, console, TRUE);

			RECT area {gap, top, width - gap, top + tabs};
			SendMessageW(tabs_, TCM_ADJUSTRECT, FALSE, reinterpret_cast<LPARAM>(&area));
			InflateRect(&area, -gap / 2, -gap / 2);
			for (const auto& page : pages_)
				MoveWindow(page->Handle(), area.left, area.top, area.right - area.left, area.bottom - area.top, TRUE);
		}

		/** @brief Updates the line about the server at the top of the window. */
		void ShowStatus() const
		{
			const auto& snapshot = GetSnapshot();
			auto status = std::format(L"{} of {} players      Load {} ms      NPCs {}      Running for {}",
			    snapshot.playerCount,
			    snapshot.maxPlayers,
			    snapshot.loadInMs,
			    snapshot.npcsDisabled ? L"off" : L"on",
			    GetUptime(snapshot.uptimeInSeconds));
			if (snapshot.secondsUntilShutdown)
				status += std::format(L"      Shuts down in {}", GetTimeLeft(*snapshot.secondsUntilShutdown));
			if (!snapshot.isWatched)
				status += L"      FLWatcher is not running";
			SetText(status_, status);
		}

		/**
		 * @brief Finds which edge of the window a place belongs to. The empty space around the controls does too, because the real edge is hard to hit:
		 * Windows only has a few invisible pixels for it, which are outside of what can be seen.
		 * @param place The place on the screen.
		 * @return What WM_NCHITTEST needs.
		 */
		LRESULT GetEdge(POINT place) const
		{
			RECT area {};
			GetClientRect(Handle(), &area);
			ScreenToClient(Handle(), &place);
			if (IsZoomed(Handle()))
				return HTCLIENT;

			const int gap = Scale(GAP);
			const bool isBottom = place.y >= area.bottom - gap;
			if (place.x < gap)
				return isBottom ? HTBOTTOMLEFT : HTLEFT;
			if (place.x >= area.right - gap)
				return isBottom ? HTBOTTOMRIGHT : HTRIGHT;
			return isBottom ? HTBOTTOM : HTCLIENT;
		}

		/**
		 * @brief Checks whether a place is in the gap between the pages and the console, which can be moved with the mouse.
		 * @param y The place in pixels.
		 * @return True if that is the case.
		 */
		bool IsOnBorder(int y) const { return y >= borderTop_ && y < borderTop_ + Scale(GAP); }

		/**
		 * @brief Moves the border between the pages and the console.
		 * @param y Where the gap between them starts, in pixels.
		 */
		void MoveConsole(int y)
		{
			RECT area {};
			GetClientRect(Handle(), &area);
			const double console = area.bottom - y - 2 * Scale(GAP);
			consoleShare_ = std::clamp(console / std::max(area.bottom, 1L), 0.1, 0.9);
			OnSize(area.right, area.bottom);
		}

		/** @brief Handles any other message of Windows. */
		std::optional<LRESULT> OnMessage(UINT message, WPARAM wParam, LPARAM lParam) override
		{
			switch (message)
			{
				case SHOW_LINES:
					console_.Show(Take(newLines));
					return 0;
				case SHOW_CHAT: {
					const auto messages = Take(newMessages);
					for (const auto& page : pages_)
						page->Show(messages);
					return 0;
				}
				case SHOW_SNAPSHOT:
					if (auto snapshot = Take(newSnapshot))
					{
						currentSnapshot = std::move(snapshot);
						ShowStatus();
						pages_[current_]->Refresh();
					}
					return 0;
				case WM_SETFOCUS:
					console_.Focus();
					return 0;
				case WM_NCHITTEST: {
					const LRESULT part = DefWindowProcW(Handle(), message, wParam, lParam);
					return part == HTCLIENT ? GetEdge({GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)}) : part;
				}
				case WM_SETCURSOR: {
					POINT mouse {};
					GetCursorPos(&mouse);
					ScreenToClient(Handle(), &mouse);
					if (reinterpret_cast<HWND>(wParam) != Handle() || LOWORD(lParam) != HTCLIENT || !IsOnBorder(mouse.y))
						return std::nullopt;
					SetCursor(LoadCursor(nullptr, IDC_SIZENS));
					return TRUE;
				}
				case WM_LBUTTONDOWN:
					if (IsOnBorder(GET_Y_LPARAM(lParam)))
					{
						grabbedAt_ = GET_Y_LPARAM(lParam) - borderTop_;
						SetCapture(Handle());
					}
					return 0;
				case WM_LBUTTONUP:
					ReleaseCapture();
					return 0;
				case WM_MOUSEMOVE:
					if (GetCapture() == Handle())
						MoveConsole(GET_Y_LPARAM(lParam) - grabbedAt_);
					return 0;
				case WM_GETMINMAXINFO:
					reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize = {Scale(850), Scale(600)};
					return 0;
				case WM_CLOSE:
					// The server has to be shut down on purpose, not by accident
					ShowWindow(Handle(), SW_MINIMIZE);
					return 0;
				case CLOSE:
					DestroyWindow(Handle());
					return 0;
				case WM_DESTROY:
					PostQuitMessage(0);
					return 0;
				default:
					return std::nullopt;
			}
		}

	  public:
		bool OnKey(HWND control, WPARAM key) override { return console_.OnKey(control, key) || pages_[current_]->OnKey(control, key); }
	};

	/**
	 * @brief Makes the controls look as in newer versions of Windows, and not as in Windows 95. It has to be asked for, because FLServer is older than that.
	 */
	static void UseNewerControls()
	{
		ACTCTXW context {sizeof(context)};
		context.dwFlags = ACTCTX_FLAG_HMODULE_VALID | ACTCTX_FLAG_RESOURCE_NAME_VALID;
		context.hModule = GetModuleHandleW(L"FLHook.dll");
		context.lpResourceName = MAKEINTRESOURCEW(100); // in Window.rc
		ULONG_PTR cookie = 0;
		if (HANDLE created = CreateActCtxW(&context); created != INVALID_HANDLE_VALUE)
			ActivateActCtx(created, &cookie);

		if (HMODULE library = LoadLibraryW(L"comctl32.dll"))
		{
			const INITCOMMONCONTROLSEX controls {sizeof(controls), ICC_WIN95_CLASSES};
			if (const auto initialize = reinterpret_cast<BOOL(WINAPI*)(const INITCOMMONCONTROLSEX*)>(GetProcAddress(library, "InitCommonControlsEx")))
				initialize(&controls);
		}
	}

	/**
	 * @brief Handles everything that happens to the window until it is closed.
	 * @param main The window.
	 */
	static void ShowMessages(Panel& main)
	{
		MSG message {};
		while (GetMessageW(&message, nullptr, 0, 0) > 0)
			HandleMessage(main, message);
	}

	/**
	 * @brief Shows the window, on a thread of its own.
	 * @param opened An event that is set when the window is open.
	 * @return 1 if the window can't be opened.
	 */
	static DWORD WINAPI Run(LPVOID opened)
	{
		UseNewerControls();
		Panel::RegisterClasses();

		RECT screen {};
		SystemParametersInfoW(SPI_GETWORKAREA, 0, &screen, 0);
		const SIZE size {std::min<LONG>(Scale(1200), screen.right - screen.left), std::min<LONG>(Scale(800), screen.bottom - screen.top)};

		MainWindow main;
		main.Create(nullptr, FULL_NAME, WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT, size);
		if (!main.Handle())
			return 1;

		if (HICON icon = LoadIconW(GetModuleHandleW(nullptr), MAKEINTRESOURCEW(128))) // that of FLServer
			SendMessageW(main.Handle(), WM_SETICON, ICON_BIG, reinterpret_cast<LPARAM>(icon));

		ShowWindow(main.Handle(), SW_SHOW);
		window = main.Handle();
		SetEvent(opened);

		ShowMessages(main);
		return 0;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// For the other threads
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Opens the window, and waits until it is there. */
	bool Open()
	{
		HANDLE opened = CreateEventW(nullptr, TRUE, FALSE, nullptr);
		thread = CreateThread(nullptr, 0, Run, opened, 0, nullptr);
		if (!thread)
			return false;

		// The thread ends if it can't open the window
		const HANDLE events[] = {opened, thread};
		WaitForMultipleObjects(2, events, FALSE, INFINITE);
		CloseHandle(opened);
		return window != nullptr;
	}

	/** @brief Closes the window. */
	void Close()
	{
		if (HWND current = window.exchange(nullptr))
		{
			PostMessageW(current, CLOSE, 0, 0);
			if (WaitForSingleObject(thread, 5000) == WAIT_TIMEOUT)
				TerminateThread(thread, 0); // its code is about to be unloaded
		}
		CloseHandle(thread);
	}

	/**
	 * @brief Leaves something for the window. It only gets a message if it does not already have one about earlier things.
	 * @param list Where it is left.
	 * @param value What is left there.
	 * @param message The message that tells the window about it.
	 */
	template<typename T>
	static void Leave(std::vector<T>& list, T value, UINT message)
	{
		bool isFirst = false;
		{
			const std::scoped_lock guard(lock);
			isFirst = list.empty();
			list.push_back(std::move(value));
		}
		if (isFirst)
			PostMessageW(window, message, 0, 0);
	}

	/** @brief Shows a line in the console of the window. */
	void Print(COLORREF color, const std::wstring& text)
	{
		Leave(newLines, {color, text}, SHOW_LINES);
	}

	/** @brief Shows a chat message in the window. */
	void ShowChat(ChatMessage message)
	{
		if (!window)
			return;

		message.time = GetTimeString(FLHookConfig::GetConst()->general.localTime).substr(11, 5); // only the hour and the minute
		Leave(newMessages, std::move(message), SHOW_CHAT);
	}

	/** @brief Copies what the window shows. */
	void Update()
	{
		static mstime lastTime = 0;
		const auto time = Hk::Time::GetUnixMiliseconds();
		if (!window || IsIconic(window) || time - lastTime < 1000)
			return;

		lastTime = time;
		auto snapshot = TakeSnapshot();
		{
			const std::scoped_lock guard(lock);
			newSnapshot = std::move(snapshot);
		}
		PostMessageW(window, SHOW_SNAPSHOT, 0, 0);
	}
} // namespace Window
