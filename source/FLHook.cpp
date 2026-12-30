#include "Global.hpp"
#include "Admin/AdminConsole.hpp"
#include "Admin/AdminSocket.hpp"
#include "Features/AddressBans.hpp"
#include "Features/ClientInfo.hpp"
#include "Features/ListServers.hpp"
#include "Commands/Commands.hpp"
#include "Helpers/Game.hpp"
#include "Helpers/Helpers.hpp"
#include "Hooks/Install.hpp"
#include "Window/Window.hpp"

const wchar_t* const FULL_NAME = L"FLHook: HD Edition " FLHOOK_VERSION;

/**
 * @brief Called by Windows when FLHook is loaded. Prepares it if this is the server.
 * @return Always true, which means that FLHook could be loaded.
 */
BOOL WINAPI DllMain(HINSTANCE /*dll*/, DWORD /*reason*/, LPVOID /*reserved*/)
{
	static bool isLoaded = false;
	if (isLoaded)
		return TRUE;

	char path[MAX_PATH];
	GetModuleFileName(nullptr, path, sizeof(path));

	if (std::wstring fileName = ToLower(ToWide(path)); fileName.find(L"flserver.exe") != -1)
	{
		isLoaded = true;

		flServerExe = GetModuleHandle(nullptr);
		InstallHooksWhenLoaded();

		CreateDirectoryA("./logs/", nullptr);
		CreateDirectoryA("./logs/debug", nullptr);
	}
	return TRUE;
}

/** @brief Loads the plugins that are chosen in the settings. */
static void LoadPlugins()
{
	CheckCommands("FLHook", GetCorePlayerCommands(), &AdminConsole::admin);
	CheckCommands("FLHook", GetCoreAdminCommands(), &AdminConsole::admin);

	if (const auto& config = FLHookConfig::GetConst()->plugins; config.loadAllPlugins)
	{
		PluginManager::Get()->LoadAll(true, &AdminConsole::admin);
	}
	else
	{
		for (const auto& name : config.plugins)
			PluginManager::Get()->Load(ToWide(name), &AdminConsole::admin, true);
	}
}

/** @brief Creates the folder for the settings of the plugins. */
static void CreateConfigFolder()
{
	std::error_code error;
	std::filesystem::create_directory("config", error);
	if (error)
		Console::ConWarn(std::format("Unable to create the config directory ({}). Plugin settings cannot be saved.", error.message()));
}

/** @brief Reads the settings of FLHook, and opens the console. */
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

/** @brief Prepares FLHook before the server starts. */
void InitFLHookBeforeStartup()
{
	char dataPath[MAX_PATH];
	GetUserDataPath(dataPath);
	CoreGlobals::Get()->accountsPath = std::string(dataPath) + "\\Accts\\MultiPlayer\\";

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

		serverDll = GetModuleHandle("server");
		InstallHooksBeforeStartup();

		LoadPlugins();
		CreateConfigFolder();

		Console::ConInfo("Loading Freelancer INIs");
		DataManager::Get()->LoadLights();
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

/** @brief Finishes the preparation when the server is running. */
void InitFLHookBeforeFirstUpdate()
{
	try
	{
		FindGameObjects();
		AddressBans::Start();
		ListServers::Start();

		InstallHooksBeforeFirstUpdate();

		Hk::Message::LoadStringDLLs();
		Window::ReadGameLists();

		for (uint client = 0; client < ClientInfo.size(); client++)
		{
			ClientInfo[client].connects = 0; // never again after this
			ClearClientInfo(client);
		}

		if (FLHookConfig::GetConst()->socket.activated)
			AdminSocket::Open();
	}
	catch (const std::exception& error)
	{
		Console::ConErr(error.what());
	}
}

/**
 * @brief Unloads FLHook from a thread of its own, because it can't unload itself while its functions are running.
 * @return Never returns.
 */
static DWORD WINAPI FLHookUnload(LPVOID /*unused*/)
{
	// Long enough for the functions of FLHook that are still running
	Sleep(1000);

	AdminConsole::Close();
	AdminSocket::Close();

	FreeLibraryAndExitThread(GetModuleHandle("FLHook"), 0);
}

/** @brief Removes everything that FLHook has changed when the server stops. */
void FLHookShutdown()
{
	AddressBans::Stop();
	ListServers::Stop();

	RemoveHooks();
	PluginManager::Get()->UnloadAll();

	AddLog(LogType::Normal, LogLevel::Info, "FLHook stops");

	CreateThread(nullptr, 0, FLHookUnload, nullptr, 0, nullptr);
}

/** @brief Runs the commands that wait in the console and on the admin socket, and updates the window. */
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
