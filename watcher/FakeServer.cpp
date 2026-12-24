// Stands in for FLServer.exe in the tests of FLWatcher. What it does is in its arguments.

#include "Features/Heartbeat.hpp"

#include <fstream>

int main(int argc, char** argv)
{
	const std::string task = argc > 1 ? argv[argc - 1] : "";
	std::ofstream("starts.txt", std::ios::app) << GetCommandLineA() << "\n";

	if (task != "never ready")
	{
		const HANDLE event = CreateEventA(nullptr, FALSE, FALSE, Heartbeat::GetName(GetCurrentProcessId()).c_str());
		for (int i = 0; i < 15; i++)
		{
			SetEvent(event);
			Sleep(100);
		}
	}

	if (task == "crash")
		TerminateProcess(GetCurrentProcess(), STATUS_ACCESS_VIOLATION);
	if (task != "close")
		Sleep(60'000); // not forever, in case the test fails
	return 0;
}
