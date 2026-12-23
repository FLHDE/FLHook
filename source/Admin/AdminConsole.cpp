#include "Admin/AdminConsole.hpp"

// Messages that start with a form of "error" are shown in red
void CConsole::DoPrint(const std::string& text)
{
	if (text.starts_with("ERROR"))
	{
		Console::ConErr(ReplaceStr(text, "ERROR", ""));
	}
	else if (text.starts_with("error"))
	{
		Console::ConErr(ReplaceStr(text, "error", ""));
	}
	else if (text.starts_with("Error"))
	{
		Console::ConErr(ReplaceStr(text, "Error", ""));
	}
	else if (text.starts_with("ERR"))
	{
		Console::ConErr(ReplaceStr(text, "ERR", ""));
	}
	else if (text.starts_with("err"))
	{
		Console::ConErr(ReplaceStr(text, "err", ""));
	}
	else
		Console::ConPrint(text);
}

std::wstring CConsole::GetAdminName()
{
	return L"Admin console";
}

namespace AdminConsole
{
	CConsole admin;

	static HANDLE input;
	static HANDLE thread;
	static CRITICAL_SECTION lock; // for the list
	static std::list<std::wstring> commands;

	static DWORD WINAPI ReadCommands(LPVOID /*unused*/)
	{
		while (true)
		{
			DWORD length = 0;
			std::string command(1024, '\0');
			if (ReadConsole(input, command.data(), command.size(), &length, nullptr))
			{
				command.resize(length);
				EnterCriticalSection(&lock);
				commands.push_back(Trim(stows(command)));
				LeaveCriticalSection(&lock);
			}
			else
				Sleep(1000); // there is no console, for example because the server runs in the background in Wine
		}
	}

	static BOOL WINAPI IgnoreClose(DWORD event)
	{
		return event == CTRL_CLOSE_EVENT;
	}

	void Open()
	{
		InitializeCriticalSection(&lock);

		AllocConsole();
		SetConsoleTitle("FLHook");

		HWND console = GetConsoleWindow();
		RECT r;
		GetWindowRect(console, &r);

		MoveWindow(console, r.left, r.top, 1366, 768, TRUE);

		SetConsoleCtrlHandler(IgnoreClose, TRUE);
		input = GetStdHandle(STD_INPUT_HANDLE);

		// change version number here:
		// https://patorjk.com/software/taag/#p=display&f=Big&t=FLHook%204.0
		std::string welcomeText = R"(
  ______ _      _    _             _      _  _    ___  
 |  ____| |    | |  | |           | |    | || |  / _ \ 
 | |__  | |    | |__| | ___   ___ | | __ | || |_| | | |
 |  __| | |    |  __  |/ _ \ / _ \| |/ / |__   _| | | |
 | |    | |____| |  | | (_) | (_) |   <     | |_| |_| |
 |_|    |______|_|  |_|\___/ \___/|_|\_\    |_(_)\___/                              
                                                                       )";
		welcomeText += "\n\n";
		DWORD _ = 0;
		WriteConsole(GetStdHandle(STD_OUTPUT_HANDLE), welcomeText.c_str(), DWORD(welcomeText.length()), &_, nullptr);
	}

	void StartReading()
	{
		thread = CreateThread(nullptr, 0, ReadCommands, nullptr, 0, nullptr);
	}

	void Close()
	{
		TerminateThread(thread, 0);
		SetConsoleCtrlHandler(IgnoreClose, FALSE);
		FreeConsole();
		DeleteCriticalSection(&lock);
	}

	void ProcessCommands()
	{
		std::list<std::wstring> newCommands;
		EnterCriticalSection(&lock);
		newCommands.swap(commands);
		LeaveCriticalSection(&lock);
		for (const auto& command : newCommands)
			admin.ExecuteCommandString(command);
	}
} // namespace AdminConsole
