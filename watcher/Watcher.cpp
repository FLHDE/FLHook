#include "Watcher.hpp"
#include "Features/Heartbeat.hpp"

#include <DbgHelp.h>
#include <TlHelp32.h>

#include <algorithm>
#include <format>
#include <fstream>
#include <future>
#include <iostream>
#include <memory>
#include <thread>

using namespace std::chrono_literals;

namespace Watcher
{
	/** @brief Closes a handle of Windows. */
	struct HandleCloser
	{
		void operator()(HANDLE handle) const { CloseHandle(handle); }
	};
	using Handle = std::unique_ptr<void, HandleCloser>;

	constexpr DWORD ACCESS = SYNCHRONIZE | PROCESS_TERMINATE | PROCESS_QUERY_INFORMATION | PROCESS_VM_READ;

	static std::ofstream logFile;

	/**
	 * @brief Describes the current time.
	 * @param format The format for strftime.
	 * @return The time.
	 */
	static std::string GetTime(const char* format)
	{
		const auto now = time(nullptr);
		tm local {};
		localtime_s(&local, &now);
		char text[64] {};
		strftime(text, sizeof(text), format, &local);
		return text;
	}

	/** @brief Opens the file that Log writes to. */
	bool OpenLog(const std::filesystem::path& file)
	{
		std::error_code error;
		std::filesystem::create_directories(file.parent_path(), error);
		logFile.open(file, std::ios::app, _SH_DENYWR);
		return logFile.is_open();
	}

	/** @brief Writes a line with the time to the console and the log. */
	void Log(const std::string& text)
	{
		const auto line = GetTime("[%Y-%m-%d %H:%M:%S] ") + text;
		std::cout << line << "\n" << std::flush;
		if (logFile.is_open())
			logFile << line << "\n" << std::flush;
	}

	/** @brief Adds FLHook.dll to the libraries that the server loads, if it isn't in dacomsrv.ini yet. */
	bool AddFLHook(const std::filesystem::path& folder)
	{
		std::error_code error;
		if (!std::filesystem::exists(folder / "FLHook.dll", error))
			return false;

		const auto file = folder / "dacomsrv.ini";
		std::ifstream input(file, std::ios::binary);
		std::string text((std::istreambuf_iterator<char>(input)), {});
		input.close();

		size_t end = 0; // of the last line in the section [Libraries]
		bool isInSection = false;
		for (size_t start = 0, next = 0; start < text.size(); start = next)
		{
			next = std::min(text.find('\n', start), text.size() - 1) + 1;
			auto line = text.substr(start, next - start);
			std::ranges::transform(line, line.begin(), [](unsigned char letter) { return static_cast<char>(std::tolower(letter)); });
			const auto first = line.find_first_not_of(" \t\r\n");
			if (first == std::string::npos)
				continue;
			if (line.find("flhook.dll") != std::string::npos)
				return line[first] != ';';
			if (line[first] == '[')
				isInSection = line.compare(first, 11, "[libraries]") == 0;
			if (isInSection)
				end = next;
		}
		if (end == 0)
		{
			Log("FLHook.dll can't be added to dacomsrv.ini, because the file has no section [Libraries].");
			return false;
		}

		const std::string lineEnd = text.find("\r\n") != std::string::npos ? "\r\n" : "\n";
		text.insert(end, text[end - 1] == '\n' ? "FLHook.dll" + lineEnd : lineEnd + "FLHook.dll");
		std::ofstream output(file, std::ios::binary);
		output << text;
		output.close();
		Log(output ? "Added FLHook.dll to dacomsrv.ini, so that the server loads it."
		           : "FLHook.dll can't be added to dacomsrv.ini. Add it yourself, at the end of [Libraries].");
		return !output.fail();
	}

	/**
	 * @brief Finds a server that already runs, for example because the watcher was started again.
	 * @param server The path of FLServer.exe. Servers in other folders don't count.
	 * @return The process, or null.
	 */
	static Handle FindRunning(const std::filesystem::path& server)
	{
		const Handle processes(CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0));
		PROCESSENTRY32W entry {.dwSize = sizeof(entry)};
		for (BOOL isFound = Process32FirstW(processes.get(), &entry); isFound; isFound = Process32NextW(processes.get(), &entry))
		{
			if (_wcsicmp(entry.szExeFile, server.filename().c_str()) != 0)
				continue;

			Handle process(OpenProcess(ACCESS, FALSE, entry.th32ProcessID));
			wchar_t file[MAX_PATH] {};
			DWORD size = MAX_PATH;
			std::error_code error;
			if (process && QueryFullProcessImageNameW(process.get(), 0, file, &size) && std::filesystem::equivalent(file, server, error))
				return process;
		}
		return nullptr;
	}

	/**
	 * @brief Starts a server.
	 * @param server The path of FLServer.exe.
	 * @param arguments What it is started with.
	 * @return The process, or null if that is not possible.
	 */
	static Handle Start(const std::filesystem::path& server, const std::wstring& arguments)
	{
		auto command = std::format(L"\"{}\" {}", server.wstring(), arguments);
		STARTUPINFOW startup {.cb = sizeof(startup)};
		PROCESS_INFORMATION process {};
		if (!CreateProcessW(server.c_str(), command.data(), nullptr, nullptr, FALSE, 0, nullptr, server.parent_path().c_str(), &startup, &process))
			return nullptr;
		CloseHandle(process.hThread);
		return Handle(process.hProcess);
	}

	/**
	 * @brief Writes a file that shows where a server hangs.
	 * @param id The process.
	 * @param file The file.
	 * @return False if that is not possible.
	 */
	static bool WriteDump(DWORD id, const std::filesystem::path& file)
	{
		const auto library = LoadLibraryW(L"dbghelp.dll");
		const auto write = library ? reinterpret_cast<decltype(&MiniDumpWriteDump)>(GetProcAddress(library, "MiniDumpWriteDump")) : nullptr;
		const Handle process(OpenProcess(ACCESS, FALSE, id));
		if (!write || !process)
			return false;

		std::error_code error;
		std::filesystem::create_directories(file.parent_path(), error);
		const HANDLE dump = CreateFileW(file.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
		if (dump == INVALID_HANDLE_VALUE)
			return false;
		const bool isWritten = write(process.get(), id, dump, MiniDumpNormal, nullptr, nullptr, nullptr);
		CloseHandle(dump);
		return isWritten;
	}

	/**
	 * @brief Ends a server that hangs, after writing down where.
	 * @param process The process.
	 * @param folder The folder of the server.
	 */
	static void Kill(HANDLE process, const std::filesystem::path& folder)
	{
		// This happens on a thread of its own, because the watcher must not hang together with the server
		const auto file = folder / "logs" / "debug" / GetTime("flserver_hangs_%Y-%m-%d_%H.%M.%S.dmp");
		std::packaged_task<bool()> task([id = GetProcessId(process), file] { return WriteDump(id, file); });
		auto result = task.get_future();
		std::thread(std::move(task)).detach();
		if (result.wait_for(30s) == std::future_status::ready && result.get())
			Log("Where it hangs is in logs\\debug\\" + file.filename().string());

		TerminateProcess(process, 1);
		while (WaitForSingleObject(process, 30'000) == WAIT_TIMEOUT)
		{
			Log("The server can't be ended. FLWatcher tries it again.");
			TerminateProcess(process, 1);
		}
	}

	/** @brief Starts a server, or takes over the one that already runs, and waits until it has ended. */
	End Watch(const std::filesystem::path& server, const std::wstring& arguments, const Limits& limits)
	{
		auto process = FindRunning(server);
		const bool wasRunning = process != nullptr;
		if (!wasRunning)
			process = Start(server, arguments);
		if (!process)
		{
			Log(std::format("The server can't be started (error {}).", GetLastError()));
			return End::NotStarted;
		}
		const auto id = GetProcessId(process.get());
		Log(std::format("The server {} (process {}).", wasRunning ? "runs already" : "starts", id));

		const Handle heartbeat(CreateEventA(nullptr, FALSE, FALSE, Heartbeat::GetName(id).c_str()));
		if (!heartbeat)
			Log("FLWatcher can't find out whether the server hangs, because another user has started it.");

		// The limits are divided, because one long wait could also be over after the computer has slept, before the server had a chance to do anything
		constexpr DWORD PARTS = 10;
		DWORD silentParts = 0;
		bool isReady = false;
		while (silentParts < PARTS)
		{
			const HANDLE handles[] = {process.get(), heartbeat.get()};
			const DWORD limit = isReady ? limits.silence : limits.start;
			const DWORD result = heartbeat ? WaitForMultipleObjects(2, handles, FALSE, limit / PARTS) : WaitForSingleObject(process.get(), INFINITE);
			if (result == WAIT_OBJECT_0)
			{
				DWORD code = 0;
				GetExitCodeProcess(process.get(), &code);
				Log(code ? std::format("The server has ended with the error 0x{:X}.", code) : "The server was closed.");
				return End::Closed;
			}
			if (result == WAIT_TIMEOUT)
			{
				silentParts++;
				continue;
			}
			if (!isReady)
				Log("The server is ready.");
			isReady = true;
			silentParts = 0;
		}

		if (isReady)
			Log(std::format("The server hangs. It has not answered for {} seconds.", limits.silence / 1000));
		else
			Log(std::format("The server was not ready after {} seconds. Do FLHook.dll and FLWatcher.exe have the same version?", limits.start / 1000));
		Kill(process.get(), server.parent_path());
		return isReady ? End::Hung : End::NotReady;
	}

	/** @brief Finds how long to wait before the server is started again. */
	std::chrono::seconds GetPause(std::chrono::seconds lastPause, std::chrono::seconds runtime)
	{
		constexpr std::chrono::seconds SHORTEST = 10s;
		constexpr std::chrono::seconds LONGEST = 5min;
		return runtime >= 10min ? SHORTEST : std::clamp(lastPause * 2, SHORTEST, LONGEST);
	}
} // namespace Watcher
