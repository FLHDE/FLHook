#include "Admin/AdminConsole.hpp"
#include "Window/Window.hpp"

#include <mutex>

/** @brief Sends an answer as it is. */
void CConsole::DoPrint(const std::string& text)
{
	Console::ConPrint(text);
}

/** @brief Sends the reason why a command did not work. */
void CConsole::DoPrintError(const std::string& text)
{
	Console::ConErr(text);
}

/** @brief Who this is, for the log. */
std::wstring CConsole::GetAdminName()
{
	return L"Admin console";
}

namespace AdminConsole
{
	CConsole admin;

	static std::mutex lock; // for the list
	static std::list<std::function<void()>> actions;

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The console of Windows. It is only used if there is no window.
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	static HANDLE thread;

	/**
	 * @brief Reads what is typed in the text console, on a thread of its own.
	 * @return Never returns.
	 */
	static DWORD WINAPI ReadCommands(LPVOID /*unused*/)
	{
		while (true)
		{
			DWORD length = 0;
			std::string command(1024, '\0');
			if (ReadConsole(GetStdHandle(STD_INPUT_HANDLE), command.data(), command.size(), &length, nullptr))
			{
				command.resize(length);
				Execute(Trim(ToWide(command)));
			}
			else
				Sleep(1000); // there is no console, for example because the server runs in the background in Wine
		}
	}

	/**
	 * @brief Keeps the server running when somebody clicks the X of the text console.
	 * @param event What has happened to the console.
	 * @return True if Windows should do nothing.
	 */
	static BOOL WINAPI IgnoreClose(DWORD event)
	{
		return event == CTRL_CLOSE_EVENT;
	}

	/** @brief Opens the text console, for servers without the window of FLHook. */
	static void OpenTextConsole()
	{
		AllocConsole();
		SetConsoleTitle("FLHook");

		HWND console = GetConsoleWindow();
		RECT area;
		GetWindowRect(console, &area);

		MoveWindow(console, area.left, area.top, 1366, 768, TRUE);

		SetConsoleCtrlHandler(IgnoreClose, TRUE);
		thread = CreateThread(nullptr, 0, ReadCommands, nullptr, 0, nullptr);
	}

	/** @brief Closes the text console. */
	static void CloseTextConsole()
	{
		TerminateThread(thread, 0);
		SetConsoleCtrlHandler(IgnoreClose, FALSE);
		FreeConsole();
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Output
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Where the admins can see what FLHook writes. */
	enum class State
	{
		Closed,
		Window,
		TextConsole,
	};

	static std::mutex outputLock;
	static State state = State::Closed;
	static std::vector<std::pair<Color, std::string>> waitingLines; // what was written before it was opened

	/**
	 * @brief Finds how a color of the console looks in the window. The bits of the colors in the console of Windows are blue, green, red and bright.
	 * @param color The color.
	 * @return The color as red, green and blue.
	 */
	static COLORREF ToRgb(Color color)
	{
		const auto bits = static_cast<uint>(color);
		const int level = bits & 8 ? 255 : 192;
		const int rest = bits & 8 ? 96 : 0; // pure colors are hard to read on black
		return RGB(bits & 4 ? level : rest, bits & 2 ? level : rest, bits & 1 ? level : rest);
	}

	/**
	 * @brief Shows a line in the window or in the text console.
	 * @param color The color.
	 * @param text The line.
	 */
	static void WriteLine(Color color, const std::string& text)
	{
		if (state == State::Window)
		{
			Window::Print(ToRgb(color), ToWide(text));
			return;
		}

		HANDLE output = GetStdHandle(STD_OUTPUT_HANDLE);
		const std::string line = text + "\n";
		DWORD written = 0;
		SetConsoleTextAttribute(output, static_cast<WORD>(color));
		WriteConsole(output, line.c_str(), static_cast<DWORD>(line.length()), &written, nullptr);
		SetConsoleTextAttribute(output, static_cast<WORD>(Color::White));
	}

	/** @brief Shows a line. */
	void Write(Color color, const std::string& text)
	{
		const std::scoped_lock guard(outputLock);
		if (state == State::Closed)
			waitingLines.emplace_back(color, text);
		else
			WriteLine(color, text);
	}

	/** @brief Opens the window of FLHook or the text console, and shows the lines that have waited for it. */
	void Open()
	{
		// https://patorjk.com/software/taag/#p=display&f=Big&t=FLHook%3A%20HDE%201.0, without the empty column on the left, so that it fits into 80 columns
		constexpr auto welcomeText = R"(
 ______ _      _    _             _         _    _ _____  ______   __     ___
|  ____| |    | |  | |           | |    _  | |  | |  __ \|  ____| /_ |   / _ \
| |__  | |    | |__| | ___   ___ | | __(_) | |__| | |  | | |__     | |  | | | |
|  __| | |    |  __  |/ _ \ / _ \| |/ / _  |  __  | |  | |  __|    | |  | | | |
| |    | |____| |  | | (_) | (_) |   < (_) | |  | | |__| | |____   | | _| |_| |
|_|    |______|_|  |_|\___/ \___/|_|\_\    |_|  |_|_____/|______|  |_|(_)\___/
)";

		const bool hasWindow = FLHookConfig::GetConst()->general.openWindow && Window::Open();
		if (!hasWindow)
			OpenTextConsole();

		const std::scoped_lock guard(outputLock);
		state = hasWindow ? State::Window : State::TextConsole;
		WriteLine(Color::White, welcomeText);
		for (const auto& [color, text] : waitingLines)
			WriteLine(color, text);
		waitingLines.clear();
	}

	/** @brief Closes the window or the text console. */
	void Close()
	{
		State previous = State::Closed;
		{
			const std::scoped_lock guard(outputLock);
			std::swap(previous, state);
		}

		if (previous == State::Window)
			Window::Close();
		else if (previous == State::TextConsole)
			CloseTextConsole();
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Commands
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Runs something on the thread of the game, after the commands that are already waiting. */
	void RunLater(std::function<void()> action)
	{
		const std::scoped_lock guard(lock);
		actions.push_back(std::move(action));
	}

	/** @brief Runs a command as if it was typed. */
	void Execute(const std::wstring& command)
	{
		RunLater([command] { admin.ExecuteCommandString(command); });
	}

	/** @brief Runs what is waiting. */
	void ProcessCommands()
	{
		std::list<std::function<void()>> newActions;
		{
			const std::scoped_lock guard(lock);
			newActions.swap(actions);
		}
		for (const auto& action : newActions)
			action();
	}
} // namespace AdminConsole
