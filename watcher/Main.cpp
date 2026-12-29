#include "Watcher.hpp"

#include <Shlwapi.h>

/**
 * @brief Tells why the program can't do anything, and leaves some time to read it before the console closes.
 * @param text The reason.
 * @return What main returns.
 */
static int Fail(const std::string& text)
{
	Watcher::Log(text);
	Sleep(10'000);
	return 1;
}

/**
 * @brief Watches the server in the folder of this program, until somebody closes the program. The server runs on then.
 * With the argument --add-flhook, it only adds FLHook to the libraries that the server loads.
 * @return 1 if there is nothing to watch, or if FLHook can't be added.
 */
int main()
{
	SetConsoleTitleW(L"FLWatcher");

	// Windows would show a message if the server crashes, and wait for somebody to close it. The server gets this setting too.
	SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);

	std::wstring program(32'768, L'\0');
	program.resize(GetModuleFileNameW(nullptr, program.data(), static_cast<DWORD>(program.size())));
	const auto folder = std::filesystem::path(program).parent_path();
	const auto server = folder / "FLServer.exe";
	if (!std::filesystem::exists(server))
		return Fail("FLWatcher.exe has to be in the same folder as FLServer.exe.");
	const std::wstring ownArguments = PathGetArgsW(GetCommandLineW());
	if (ownArguments == L"--add-flhook") // the installer uses this
		return Watcher::AddFLHook(folder) ? 0 : 1;
	if (!Watcher::OpenLog(folder / "logs" / "FLWatcher.log"))
		return Fail("FLWatcher runs already, or it can't write to logs\\FLWatcher.log.");
	Watcher::AddFLHook(folder);

	// Without -c, FLServer waits until somebody presses OK
	const auto arguments = L"-c " + ownArguments;

	std::chrono::seconds pause {};
	while (true)
	{
		const auto start = std::chrono::steady_clock::now();
		Watcher::Watch(server, arguments);
		pause = Watcher::GetPause(pause, std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - start));
		Watcher::Log("It starts again in " + std::to_string(pause.count()) + " seconds.");
		Sleep(static_cast<DWORD>(pause.count()) * 1000);
	}
}
