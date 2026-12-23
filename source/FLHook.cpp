#include "Global.hpp"
#include "AdminSocket.hpp"
#include "CConsole.h"

#include "Hooks/Interface.hpp"
#include "Memory/MemoryManager.hpp"

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

HANDLE hProcFL = 0;
HMODULE hModServer = 0;
HMODULE hModCommon = 0;
HMODULE hModRemoteClient = 0;
HMODULE hMe = 0;
HMODULE hModDPNet = 0;
HMODULE hModDaLib = 0;
HMODULE hModContent = 0;
HANDLE hConsoleThread;

HANDLE hConsoleIn;
HANDLE hConsoleOut;
HANDLE hConsoleErr;

std::list<std::wstring*> lstConsoleCmds;

CRITICAL_SECTION cs;

bool bExecuted = false;

CConsole AdminConsole;

st6_malloc_t st6_malloc;
st6_free_t st6_free;

bool flhookReady;

///////////////////////////////////////////////////////////////////////////////////////////////////////////////

bool Init();

/**************************************************************************************************************
DllMain
**************************************************************************************************************/

FARPROC fpOldUpdate;

BOOL WINAPI DllMain(HINSTANCE /*hinstDLL*/, DWORD /*fdwReason*/, LPVOID /*lpvReserved*/)
{
	if (bExecuted)
		return TRUE;

	char szFile[MAX_PATH];
	GetModuleFileName(0, szFile, sizeof(szFile));

	if (std::wstring wscFileName = ToLower(stows(szFile)); wscFileName.find(L"flserver.exe") != -1)
	{ 
		// We need to init our memory hooks before anything is loaded!
		MemoryManager::i()->AddHooks();

		bExecuted = true;

		// redirect IServerImpl::Update
		FARPROC fpLoop = (FARPROC)IServerImplHook::Update;
		void* pAddress = (void*)((char*)GetModuleHandle(0) + ADDR_UPDATE);
		ReadProcMem(pAddress, &fpOldUpdate, 4);
		WriteProcMem(pAddress, &fpLoop, 4);

		// install startup hook
		FARPROC fpStartup = (FARPROC)IServerImplHook::Startup;
		pAddress = (void*)((char*)GetModuleHandle(0) + ADDR_STARTUP);
		WriteProcMem(pAddress, &fpStartup, 4);

		// install shutdown hook
		FARPROC fpShutdown = (FARPROC)IServerImplHook::Shutdown;
		pAddress = (void*)((char*)GetModuleHandle(0) + ADDR_SHUTDOWN);
		WriteProcMem(pAddress, &fpShutdown, 4);

		// create log dirs
		CreateDirectoryA("./logs/", NULL);
		CreateDirectoryA("./logs/debug", NULL);
	}
	return TRUE;
}

/**************************************************************************************************************
Replace FLServer's exception handler with our own.
**************************************************************************************************************/
#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
BYTE oldSetUnhandledExceptionFilter[5];

LONG WINAPI FLHookTopLevelFilter(struct _EXCEPTION_POINTERS* pExceptionInfo)
{
	AddLog(LogType::Normal, LogLevel::Critical, "!!TOP LEVEL EXCEPTION!!");
	SEHException ex(0, pExceptionInfo);
	WriteMiniDump(&ex);
	return EXCEPTION_EXECUTE_HANDLER; // EXCEPTION_CONTINUE_SEARCH;
}

LPTOP_LEVEL_EXCEPTION_FILTER WINAPI Cb_SetUnhandledExceptionFilter(LPTOP_LEVEL_EXCEPTION_FILTER /*lpTopLevelExceptionFilter*/)
{
	return NULL;
}
#endif

/**************************************************************************************************************
thread that reads console input
**************************************************************************************************************/

void __stdcall ReadConsoleEvents()
{
	while (true)
	{
		DWORD dwBytesRead = 0;
		std::string cmd;
		cmd.resize(1024);
		if (ReadConsole(hConsoleIn, cmd.data(), cmd.size(), &dwBytesRead, nullptr))
		{
			if (cmd[cmd.length() - 1] == '\n')
				cmd = cmd.substr(0, cmd.length() - 1);
			if (cmd[cmd.length() - 1] == '\r')
				cmd = cmd.substr(0, cmd.length() - 1);

			std::wstring wscCmd = stows(cmd);
			EnterCriticalSection(&cs);
			auto pwscCmd = new std::wstring;
			*pwscCmd = wscCmd;
			lstConsoleCmds.push_back(pwscCmd);
			LeaveCriticalSection(&cs);
		}
	}
}

/**************************************************************************************************************
handles console events
**************************************************************************************************************/

BOOL WINAPI ConsoleHandler(DWORD dwCtrlType)
{
	switch (dwCtrlType)
	{
		case CTRL_CLOSE_EVENT: {
			return TRUE;
		}
		break;
	}

	return FALSE;
}

/**************************************************************************************************************
init
**************************************************************************************************************/

void FLHookInit_Pre()
{
	InitializeCriticalSection(&cs);
	hProcFL = GetModuleHandle(0);

	// Get direct pointers to malloc and free for st6 to prevent debug heap
	// issues
	{
		const auto dll = GetModuleHandle(TEXT("msvcrt.dll"));
		if (!dll)
			throw std::runtime_error("msvcrt.dll");

		st6_malloc = reinterpret_cast<st6_malloc_t>(GetProcAddress(dll, "malloc"));
		st6_free = reinterpret_cast<st6_free_t>(GetProcAddress(dll, "free"));
	}

	// start console
	AllocConsole();
	SetConsoleTitle("FLHook");

	HWND console = GetConsoleWindow();
	RECT r;
	GetWindowRect(console, &r);

	MoveWindow(console, r.left, r.top, 1366, 768, TRUE);

	SetConsoleCtrlHandler(ConsoleHandler, TRUE);
	hConsoleIn = GetStdHandle(STD_INPUT_HANDLE);
	hConsoleOut = GetStdHandle(STD_OUTPUT_HANDLE);
	hConsoleErr = GetStdHandle(STD_ERROR_HANDLE);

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
	try
	{
		// Load our settings before anything that might need access to debug mode
		LoadSettings();

		// Initialize the log files. Being unable to write them is not fatal; FLHook carries on with whatever
		// logging it managed to set up so that an unwritable install directory cannot stop the server booting.
		if (!InitLogs())
		{
			Console::ConWarn("One or more log files could not be created. Check that the account running FLServer has write access "
			                 "to the FLHook directory. FLHook will continue without them.");
		}

		// Setup needed debug tools
		DebugTools::i()->Init();

		// get module handles
		if (!(hModServer = GetModuleHandle("server")))
			throw std::runtime_error("server.dll not loaded");

		DWORD id = 0;
		hConsoleThread = CreateThread(nullptr, 0, reinterpret_cast<LPTHREAD_START_ROUTINE>(ReadConsoleEvents), nullptr, 0, &id);
		PluginManager::i();

		CheckCommands("FLHook", corePlayerCommands, &AdminConsole);
		CheckCommands("FLHook", coreAdminCommands, &AdminConsole);

		if (const auto config = FLHookConfig::c(); config->plugins.loadAllPlugins)
		{
			PluginManager::i()->loadAll(true, &AdminConsole);
		}
		else
		{
			for (auto& i : config->plugins.plugins)
			{
				PluginManager::i()->load(stows(i), &AdminConsole, true);
			}
		}

		if (!std::filesystem::exists("config"))
		{
			std::error_code ec;
			std::filesystem::create_directory("config", ec);
			if (ec)
			{
				Console::ConWarn(std::format("Unable to create the config directory ({}). Plugin settings cannot be saved.", ec.message()));
			}
		}

		Console::ConInfo("Loading Freelancer INIs");
		const auto dataManager = DataManager::i();

		dataManager->LoadLights();

		Hk::Ini::CharacterInit();
		Hk::Personalities::LoadPersonalities();

		PatchClientImpl();

#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
		// Install our own exception handler to automatically log minidumps.
		::SetUnhandledExceptionFilter(FLHookTopLevelFilter);

		// Hook the kernel SetUnhandledExceptionFilter function to prevent
		// newer versions of the crt disabling our filter function if a buffer
		// overrun is detected.
		HMODULE ernel32 = LoadLibrary("kernel32.dll");
		if (ernel32)
		{
			void* dwOrgEntry = GetProcAddress(ernel32, "SetUnhandledExceptionFilter");
			if (dwOrgEntry)
			{
				DWORD offset = (char*)dwOrgEntry - (char*)ernel32;

				ReadProcMem((char*)ernel32 + offset, oldSetUnhandledExceptionFilter, 5);

				BYTE patch[] = {0xE9};
				WriteProcMem((char*)ernel32 + offset, patch, 1);
				PatchCallAddr((char*)ernel32, offset, (char*)Cb_SetUnhandledExceptionFilter);
			}
		}
#endif

		CallPluginsAfter(HookedCall::FLHook__LoadSettings);
	}
	catch (char* szError)
	{
		Console::ConErr(std::format("CRITICAL! {}\n", szError));
		exit(EXIT_FAILURE);
	}
	catch (std::filesystem::filesystem_error& error)
	{
		Console::ConErr(std::format("Failed to create directory {}\n{}", error.path1().generic_string(), error.what()));
	}
	catch (const std::exception& ex)
	{
		// FLServer calls us through a plain __stdcall hook, so anything that escapes this function kills
		// the process with "abnormal program termination" instead of anything diagnosable.
		Console::ConErr(std::format("CRITICAL! FLHook failed to initialise: {}", ex.what()));
	}
	catch (...)
	{
		Console::ConErr("CRITICAL! FLHook failed to initialise due to an unknown error.");
	}
}

bool FLHookInit()
{
	bool bInitHookExports = false;

	try
	{
		// get module handles
		if (!(hModServer = GetModuleHandle("server")))
			throw std::runtime_error("server.dll not loaded");
		if (!(hModRemoteClient = GetModuleHandle("remoteclient")))
			throw std::runtime_error("remoteclient.dll not loaded");
		if (!(hModCommon = GetModuleHandle("common")))
			throw std::runtime_error("common.dll not loaded");
		if (!(hModDPNet = GetModuleHandle("dpnet")))
			throw std::runtime_error("dpnet.dll not loaded");
		if (!(hModDaLib = GetModuleHandle("dalib")))
			throw std::runtime_error("dalib.dll not loaded");
		if (!(hModContent = GetModuleHandle("content")))
			throw std::runtime_error("content.dll not loaded");
		if (!(hMe = GetModuleHandle("FLHook")))
			throw std::runtime_error("FLHook.dll not loaded");

		// init hooks
		if (!InitHookExports())
			throw std::runtime_error("InitHookExports failed");

		bInitHookExports = true;
		if (FLHookConfig::c()->socket.activated)
			AdminSocket::Open();
	}
	catch (const std::exception& error)
	{
		AdminSocket::CloseListeners();
		Console::ConErr(error.what());

		// If only the admin socket is unavailable, everything else can still be used.
		return bInitHookExports;
	}

	return true;
}

/**************************************************************************************************************
shutdown
**************************************************************************************************************/

void FLHookUnload()
{
	// bad but working..
	Sleep(1000);

	// unload console
	TerminateThread(hConsoleThread, 0);
	SetConsoleCtrlHandler(ConsoleHandler, FALSE);
	FreeConsole();

	// quit network sockets
	AdminSocket::Close();

	// free blowfish encryption data
	if (const FLHookConfig* config = FLHookConfig::i(); config->socket.bfCTX)
	{
		ZeroMemory(config->socket.bfCTX, sizeof(config->socket.bfCTX));
		free(config->socket.bfCTX);
	}

	// misc
	DeleteCriticalSection(&cs);

	// finish
	FreeLibraryAndExitThread(hMe, 0);
}

void FLHookShutdown()
{
	TerminateThread(hThreadResolver, 0);

	// unload update hook
	void* pAddress = (void*)((char*)hProcFL + ADDR_UPDATE);
	WriteProcMem(pAddress, &fpOldUpdate, 4);

	// unload hooks
	UnloadHookExports();

#ifndef DISABLE_EXTENDED_EXCEPTION_LOGGING
	// If extended exception logging is in use, restore patched functions
	HMODULE ernel32 = GetModuleHandle("kernel32.dll");
	if (ernel32)
	{
		void* dwOrgEntry = GetProcAddress(ernel32, "SetUnhandledExceptionFilter");
		if (dwOrgEntry)
		{
			DWORD offset = (char*)dwOrgEntry - (char*)ernel32;
			WriteProcMem((char*)ernel32 + offset, oldSetUnhandledExceptionFilter, 5);
		}
	}
	// And restore the default exception filter.
	SetUnhandledExceptionFilter(0);
#endif

	AddLog(LogType::Normal, LogLevel::Err, "-------------------");

	// unload rest
	DWORD id = 0;
	DWORD dwParam = 0;
	CreateThread(0, 0, (LPTHREAD_START_ROUTINE)FLHookUnload, &dwParam, 0, &id);
}

/**************************************************************************************************************
check for pending admin commands in console or socket and execute them
**************************************************************************************************************/

void ProcessPendingCommands()
{
	TRY_HOOK
	{
		// check for new console commands
		EnterCriticalSection(&cs);
		while (!lstConsoleCmds.empty())
		{
			std::wstring* pwscCmd = lstConsoleCmds.front();
			lstConsoleCmds.pop_front();
			if (pwscCmd)
			{
				AdminConsole.ExecuteCommandString(Trim(*pwscCmd));
				delete pwscCmd;
			}
		}
		LeaveCriticalSection(&cs);

		AdminSocket::ProcessCommands();
	}
	CATCH_HOOK({})
}
