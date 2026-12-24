#include "Global.hpp"
#include "Admin/AdminConsole.hpp"
#include "Admin/AdminSocket.hpp"
#include "Features/AddressBans.hpp"
#include "Features/ClientInfo.hpp"
#include "Commands/Commands.hpp"
#include "Helpers/Game.hpp"
#include "Helpers/Helpers.hpp"
#include "Hooks/Install.hpp"
#include "Window/Window.hpp"

/**************************************************************************************************************
DllMain
**************************************************************************************************************/

BOOL WINAPI DllMain(HINSTANCE /*hinstDLL*/, DWORD /*fdwReason*/, LPVOID /*lpvReserved*/)
{
	static bool isLoaded = false;
	if (isLoaded)
		return TRUE;

	char szFile[MAX_PATH];
	GetModuleFileName(nullptr, szFile, sizeof(szFile));

	if (std::wstring wscFileName = ToLower(stows(szFile)); wscFileName.find(L"flserver.exe") != -1)
	{
		isLoaded = true;

		hProcFL = GetModuleHandle(nullptr);
		InstallHooksWhenLoaded();

		// create log dirs
		CreateDirectoryA("./logs/", nullptr);
		CreateDirectoryA("./logs/debug", nullptr);
	}
	return TRUE;
}

/**************************************************************************************************************
init
**************************************************************************************************************/

static void LoadPlugins()
{
	CheckCommands("FLHook", GetCorePlayerCommands(), &AdminConsole::admin);
	CheckCommands("FLHook", GetCoreAdminCommands(), &AdminConsole::admin);

	if (const auto& config = FLHookConfig::c()->plugins; config.loadAllPlugins)
	{
		PluginManager::i()->loadAll(true, &AdminConsole::admin);
	}
	else
	{
		for (const auto& name : config.plugins)
			PluginManager::i()->load(stows(name), &AdminConsole::admin, true);
	}
}

static void CreateConfigFolder()
{
	std::error_code error;
	std::filesystem::create_directory("config", error);
	if (error)
		Console::ConWarn(std::format("Unable to create the config directory ({}). Plugin settings cannot be saved.", error.message()));
}

static void OpenConsole()
{
	// The settings come first, because they decide whether there is a window and whether it shows debug messages.
	try
	{
		LoadSettings();
	}
	catch (const std::exception& ex)
	{
		Console::ConErr(std::format("Unable to load the settings of FLHook: {}", ex.what()));
	}

	AdminConsole::Open();
}

void FLHookInit_Pre()
{
	char szDataPath[MAX_PATH];
	GetUserDataPath(szDataPath);
	CoreGlobals::i()->accPath = std::string(szDataPath) + "\\Accts\\MultiPlayer\\";

	FindMemoryFunctions();
	OpenConsole();

	try
	{
		// Initialize the log files. Being unable to write them is not fatal; FLHook carries on with whatever
		// logging it managed to set up so that an unwritable install directory cannot stop the server booting.
		if (!InitLogs())
		{
			Console::ConWarn("One or more log files could not be created. Check that the account running FLServer has write access "
			                 "to the FLHook directory. FLHook will continue without them.");
		}

		hModServer = GetModuleHandle("server");
		InstallHooksBeforeStartup();

		LoadPlugins();
		CreateConfigFolder();

		Console::ConInfo("Loading Freelancer INIs");
		DataManager::i()->LoadLights();
		Hk::Personalities::LoadPersonalities();

		CallPluginsAfter(HookedCall::FLHook__LoadSettings);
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

void FLHookInit()
{
	try
	{
		FindGame();
		AddressBans::Start();

		InstallHooksBeforeFirstUpdate();

		// Load DLLs for strings
		Hk::Message::LoadStringDLLs();
		Window::ReadGameLists();

		for (uint client = 0; client < ClientInfo.size(); client++)
		{
			ClientInfo[client].iConnects = 0; // only set to 0 on start
			ClearClientInfo(client);
		}

		// If the admin socket is unavailable, everything else can still be used.
		if (FLHookConfig::c()->socket.activated)
			AdminSocket::Open();
	}
	catch (const std::exception& error)
	{
		AdminSocket::CloseListeners();
		Console::ConErr(error.what());
	}
}

/**************************************************************************************************************
shutdown
**************************************************************************************************************/

static DWORD WINAPI FLHookUnload(LPVOID /*unused*/)
{
	// bad but working..
	Sleep(1000);

	AdminConsole::Close();
	AdminSocket::Close();

	FreeLibraryAndExitThread(GetModuleHandle("FLHook"), 0);
}

void FLHookShutdown()
{
	AddressBans::Stop();

	RemoveHooks();
	PluginManager::i()->unloadAll();

	AddLog(LogType::Normal, LogLevel::Info, "FLHook stops");

	// unload rest
	CreateThread(nullptr, 0, FLHookUnload, nullptr, 0, nullptr);
}

/**************************************************************************************************************
check for pending admin commands in console or socket and execute them
**************************************************************************************************************/

void ProcessPendingCommands()
{
	TRY_HOOK
	{
		AdminConsole::ProcessCommands();
		AdminSocket::ProcessCommands();
		Window::Update();
	}
	CATCH_HOOK({})
}
