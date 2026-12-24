#include "Window/Window.hpp"
#include "Admin/AdminConsole.hpp"
#include "Window/Controls.hpp"
#include "Window/Snapshot.hpp"

#include <atomic>
#include <mutex>

namespace Window
{
	constexpr UINT SHOW_LINES = WM_APP + 1;
	constexpr UINT SHOW_SNAPSHOT = WM_APP + 2;
	constexpr UINT CLOSE = WM_APP + 3;

	static HANDLE thread = nullptr;
	static std::atomic<HWND> window = nullptr;

	// What the other threads have left for the window
	static std::mutex lock;
	static std::vector<Line> newLines;
	static std::shared_ptr<const Snapshot> newSnapshot;

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The window. All of this runs on its own thread.
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	//! The console: what FLHook writes, and a line to type commands
	class ConsolePanel final : public Panel
	{
		LineView lines_;
		HWND input_ = nullptr;
		HWND run_ = nullptr;
		std::vector<std::wstring> history_;
		size_t historyPosition_ = 0;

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

		void ShowFromHistory(size_t position)
		{
			historyPosition_ = std::min(position, history_.size());
			SetText(input_, historyPosition_ < history_.size() ? history_[historyPosition_] : L"");
			SendMessageW(input_, EM_SETSEL, 0x7FFF, 0x7FFF);
		}

		void OnCreate() override
		{
			lines_.Create(*this, GetConsoleFont(), RGB(12, 12, 12));
			input_ = AddTextField();
			SendMessageW(input_, WM_SETFONT, reinterpret_cast<WPARAM>(GetConsoleFont()), FALSE);
			run_ = AddButton(L"Run", [this] { Run(); });
		}

		void OnSize(int width, int height) override
		{
			const int row = Scale(ROW);
			const int gap = Scale(GAP);
			const int button = Scale(80);
			MoveWindow(lines_.Handle(), 0, 0, width, height - row - gap / 2, TRUE);
			MoveWindow(input_, 0, height - row, width - button - gap / 2, row, TRUE);
			MoveWindow(run_, width - button, height - row, button, row, TRUE);
		}

	  public:
		void Show(const std::vector<Line>& lines) const { lines_.Append(lines); }
		void Focus() const { SetFocus(input_); }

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

	class MainWindow final : public Panel
	{
		HWND status_ = nullptr;
		ConsolePanel console_;

		void OnCreate() override
		{
			status_ = AddLabel(L"The server is starting...");
			console_.Create(Handle());
			ShowWindow(console_.Handle(), SW_SHOW);
		}

		void OnSize(int width, int height) override
		{
			const int gap = Scale(GAP);
			const int row = Scale(ROW);
			MoveWindow(status_, gap, gap, width - 2 * gap, row - gap / 2, TRUE);
			MoveWindow(console_.Handle(), gap, row + gap, width - 2 * gap, height - row - 2 * gap, TRUE);
		}

		void ShowStatus(const Snapshot& snapshot) const
		{
			SetText(status_,
			    std::format(L"{} of {} players      Load {} ms      NPCs {}      Running for {}",
			        snapshot.playerCount,
			        snapshot.maxPlayers,
			        snapshot.loadInMs,
			        snapshot.npcsDisabled ? L"off" : L"on",
			        GetUptime(snapshot.uptimeInSeconds)));
		}

		std::optional<LRESULT> OnMessage(UINT message, WPARAM /*wParam*/, LPARAM lParam) override
		{
			switch (message)
			{
				case SHOW_LINES: {
					std::vector<Line> lines;
					{
						const std::scoped_lock guard(lock);
						lines.swap(newLines);
					}
					console_.Show(lines);
					return 0;
				}
				case SHOW_SNAPSHOT: {
					std::shared_ptr<const Snapshot> snapshot;
					{
						const std::scoped_lock guard(lock);
						snapshot.swap(newSnapshot);
					}
					if (snapshot)
						ShowStatus(*snapshot);
					return 0;
				}
				case WM_SETFOCUS:
					console_.Focus();
					return 0;
				case WM_GETMINMAXINFO:
					reinterpret_cast<MINMAXINFO*>(lParam)->ptMinTrackSize = {Scale(700), Scale(450)};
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
		bool OnKey(HWND control, WPARAM key) override { return console_.OnKey(control, key); }
	};

	//! Without this, the controls look as in Windows 95. It has to be asked for, because FLServer is older than their newer look.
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

	static void ShowMessages(Panel& main)
	{
		MSG message {};
		while (GetMessageW(&message, nullptr, 0, 0) > 0)
		{
			if (message.message == WM_KEYDOWN && main.OnKey(message.hwnd, message.wParam))
				continue;
			if (IsDialogMessageW(main.Handle(), &message)) // the Tab key goes to the next control
				continue;
			TranslateMessage(&message);
			DispatchMessageW(&message);
		}
	}

	static DWORD WINAPI Run(LPVOID opened)
	{
		UseNewerControls();
		Panel::RegisterClasses();

		RECT screen {};
		SystemParametersInfoW(SPI_GETWORKAREA, 0, &screen, 0);
		const SIZE size {std::min<LONG>(Scale(1200), screen.right - screen.left), std::min<LONG>(Scale(800), screen.bottom - screen.top)};

		MainWindow main;
		main.Create(nullptr, L"FLHook", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, WS_EX_CONTROLPARENT, size);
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

	void Print(COLORREF color, const std::wstring& text)
	{
		bool isFirst = false;
		{
			const std::scoped_lock guard(lock);
			isFirst = newLines.empty();
			newLines.push_back({color, text});
		}
		if (isFirst)
			PostMessageW(window, SHOW_LINES, 0, 0);
	}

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
