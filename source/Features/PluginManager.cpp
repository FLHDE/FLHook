#include "Global.hpp"
#include "Commands/Commands.hpp"

using ExportPluginInfoT = void (*)(PluginInfo*);

// By the name of the plugin
static std::map<std::string, PluginCommunicator*> pluginCommunicators;
/** @brief Offers functions to other plugins. */
void PluginCommunicator::ExportPluginCommunicator(PluginCommunicator* communicator)
{
	pluginCommunicators[communicator->plugin] = communicator;
}

/** @brief Tells all listeners that something has happened. */
void PluginCommunicator::Dispatch(int id, void* data) const
{
	for (const auto& i : listeners)
	{
		i.second(id, data);
	}
}

/** @brief Adds a function that is called for each event. */
void PluginCommunicator::AddListener(const std::string& listener, EventSubscription event)
{
	listeners[listener] = event;
}

/** @brief Finds the functions that another plugin offers. */
PluginCommunicator* PluginCommunicator::ImportPluginCommunicator(const std::string& plugin, PluginCommunicator::EventSubscription subscription)
{
	const auto el = pluginCommunicators.find(plugin);
	if (el == pluginCommunicators.end())
		return nullptr;

	if (subscription != nullptr)
	{
		el->second->AddListener(plugin, subscription);
	}
	return el->second;
}

/**
 * @brief Lets a plugin end what it does in the background, and removes it from the memory.
 * @param plugin The plugin.
 */
static void Remove(const PluginData& plugin)
{
	if (plugin.info->beforeUnload_)
		plugin.info->beforeUnload_();
	FreeLibrary(plugin.dll);
}

/** @brief Forgets all plugins. */
void PluginManager::ClearData(bool free)
{
	if (free)
	{
		pluginCommunicators.clear(); // they are in the DLLs of the plugins
		for (const auto& plugin : plugins_)
			if (plugin->mayUnload)
				Remove(*plugin);
	}
	plugins_.clear();

	for (auto& plugin : pluginHooks_)
		plugin.clear();
}

// Plugins can use every hook point before and after the call, except these: there is no step after them.
constexpr HookedCall hooksWithoutAfter[] = {
    HookedCall::IEngine__CShip__Destroy,
    HookedCall::IEngine__LaunchPosition,
    HookedCall::IEngine__ShipDestroyed,
    HookedCall::IEngine__BaseDestroyed,
    HookedCall::IEngine__GuidedHit,
    HookedCall::IEngine__DamageHit,
    HookedCall::IEngine__AllowPlayerDamage,
    HookedCall::IEngine__SendDeathMessage,
    HookedCall::FLHook__TimerCheckKick,
    HookedCall::FLHook__TimerNPCAndF1Check,
    HookedCall::FLHook__UserCommand__Process,
    HookedCall::FLHook__AdminCommand__Process,
    HookedCall::FLHook__ProcessEvent,
    HookedCall::IChat__SendChat,
    HookedCall::IServerImpl__Shutdown,
};

// These are the other way round. FLHook only tells plugins that it has done this.
constexpr HookedCall hooksWithoutBefore[] = {
    HookedCall::IEngine__CShip__Init,
    HookedCall::FLHook__LoadSettings,
    HookedCall::FLHook__LoadCharacterSettings,
    HookedCall::FLHook__ClearClientInfo,
    HookedCall::FLHook__MoveCharacter,
    HookedCall::FLHook__SendPrivateChat,
};

/**
 * @brief Checks whether plugins can be called at a step of a function.
 * @param call The function.
 * @param step Before or after it.
 * @return True if that is the case.
 */
static bool HasStep(HookedCall call, HookStep step)
{
	if (step == HookStep::After)
		return std::ranges::find(hooksWithoutAfter, call) == std::end(hooksWithoutAfter);

	return std::ranges::find(hooksWithoutBefore, call) == std::end(hooksWithoutBefore);
}

/** @brief Starts without any plugins. */
PluginManager::PluginManager()
{
	ClearData(false);
}

/** @brief Forgets all plugins. */
PluginManager::~PluginManager()
{
	ClearData(false);
}

/** @brief Unloads a plugin. */
cpp::result<std::wstring, Error> PluginManager::Unload(const std::string& name)
{
	const auto pluginIterator = std::ranges::find_if(plugins_, [&name](const std::shared_ptr<PluginData>& data) { return name == data->shortName; });

	if (pluginIterator == end())
		return cpp::fail(Error::PluginNotFound);

	// A copy, because it is still needed after erase()
	const auto plugin = *pluginIterator; // NOLINT(performance-unnecessary-copy-initialization)

	if (!plugin->mayUnload)
		return cpp::fail(Error::PluginCannotBeUnloaded);

	HMODULE dll = plugin->dll;

	std::wstring dllName = plugin->dllName;
	Console::ConPrint(std::format("Unloading {} ({})", plugin->name, ToNarrow(plugin->dllName)));

	for (const auto& hook : plugin->info->hooks_)
	{
		auto& list = pluginHooks_[GetHookIndex(hook.targetFunction_, hook.step_)];

		std::erase_if(list, [dll](const PluginHookData& x) { return x.plugin->dll == dll; });
	}

	pluginCommunicators.erase(plugin->name); // other plugins must not call it anymore
	plugins_.erase(pluginIterator);
	version_++;

	Remove(*plugin);
	return dllName;
}

/** @brief Lets a plugin read its settings again. */
cpp::result<void, Error> PluginManager::Reload(const std::string& name, CCmds* adminInterface)
{
	const auto plugin = std::ranges::find_if(plugins_, [&name](const auto& data) { return name == data->shortName; });
	if (plugin == end())
		return cpp::fail(Error::PluginNotFound);

	const auto& hooks = (*plugin)->info->hooks_;
	if (const auto hook = std::ranges::find(hooks, HookedCall::FLHook__LoadSettings, &PluginHook::targetFunction_); hook != hooks.end())
	{
		hook->hookFunction_();
		adminInterface->Print(std::format("{} has read its settings again.", (*plugin)->name));
		return {};
	}

	const auto dllName = Unload(name);
	if (dllName.has_error())
		return cpp::fail(dllName.error());

	Load(dllName.value(), adminInterface, false);
	return {};
}

/** @brief Unloads all plugins. */
void PluginManager::UnloadAll()
{
	ClearData(true);
}

/**
 * @brief Checks whether a plugin was made for this version of FLHook.
 * @param dll The plugin.
 * @param dllName The name of its DLL.
 * @return What is wrong, or an empty text.
 */
static std::string GetProblemWithVersion(HMODULE dll, const std::string& dllName)
{
	const auto getVersion = reinterpret_cast<void (*)(PluginVersion*)>(GetProcAddress(dll, "ExportPluginVersion"));
	if (!getVersion)
		return std::format("{} does not tell for which version of FLHook it was made.", dllName);

	PluginVersion version;
	getVersion(&version);
	if (version.major == CURRENT_VERSION.major && version.minor <= CURRENT_VERSION.minor)
		return "";

	return std::format("{} was made for another version of FLHook. It has the plugin version {}.{}, but this FLHook has {}.{}.",
	    dllName,
	    version.major,
	    version.minor,
	    CURRENT_VERSION.major,
	    CURRENT_VERSION.minor);
}

/**
 * @brief Reads what a plugin says about itself.
 * @param dll The plugin. Its code doesn't have to be ready to run.
 * @return The description. A text is empty if the plugin doesn't have it.
 */
static PluginDescription GetDescription(HMODULE dll)
{
	const auto getText = [dll](const char* name) -> std::string {
		const auto* text = reinterpret_cast<const char*>(GetProcAddress(dll, name));
		return text ? text : "";
	};
	return {getText("ExportPluginName"), getText("ExportPluginShortName"), getText("ExportPluginDescription")};
}

/** @brief Reads what a plugin says about itself, without running anything in it. */
PluginDescription PluginManager::ReadDescription(const std::filesystem::path& file)
{
	// With this flag, Windows calls no function of the DLL, and doesn't look for the DLLs that it needs
	const HMODULE dll = LoadLibraryExW(file.c_str(), nullptr, DONT_RESOLVE_DLL_REFERENCES);
	if (!dll)
		return {};

	auto description = GetDescription(dll);
	FreeLibrary(dll);
	return description;
}

/**
 * @brief Checks whether a plugin can be used.
 * @param description What the plugin says about itself.
 * @param info What the plugin has told FLHook.
 * @param dllName The name of its DLL.
 * @param startup Whether the server is just starting.
 * @return What is wrong, or an empty text.
 */
static std::string GetProblemWithPlugin(const PluginDescription& description, const PluginInfo& info, const std::string& dllName, bool startup)
{
	if (description.shortName.empty() || description.name.empty())
		return std::format("{} has no name or no short name.", dllName);

	if (!info.returnCode_)
		return std::format("{} has no return code.", dllName);

	// A plugin that can't be unloaded is important to the server, so it can't be loaded later than all others either
	if (!info.mayUnload_ && !startup)
		return std::format("{} can only be loaded when the server starts.", dllName);

	return "";
}

/** @brief Adds the hooks of a plugin, except those that can't work. */
void PluginManager::AddHooks(const std::shared_ptr<PluginData>& plugin, CCmds* adminInterface)
{
	for (const auto& hook : plugin->info->hooks_)
	{
		if (!hook.hookFunction_)
		{
			adminInterface->Fail(std::format("{} has a hook without a function: {}", ToNarrow(plugin->dllName), magic_enum::enum_name(hook.targetFunction_)));
		}
		else if (!HasStep(hook.targetFunction_, hook.step_))
		{
			adminInterface->Fail(std::format("{} has a hook for a step that does not exist: {} of {}",
			    ToNarrow(plugin->dllName),
			    magic_enum::enum_name(hook.step_),
			    magic_enum::enum_name(hook.targetFunction_)));
		}
		else
		{
			auto& hooks = pluginHooks_[GetHookIndex(hook.targetFunction_, hook.step_)];
			hooks.emplace_back(hook.targetFunction_, hook.hookFunction_, hook.step_, hook.priority_, plugin);
			std::ranges::stable_sort(hooks, std::ranges::greater {}, &PluginHookData::priority);
		}
	}
}

/** @brief Loads a plugin. */
void PluginManager::Load(const std::wstring& fileName, CCmds* adminInterface, bool startup)
{
	std::wstring dllName = fileName;
	if (dllName.find(L".dll") == std::string::npos)
		dllName.append(L".dll");

	if (std::ranges::any_of(plugins_, [&dllName](const auto& plugin) { return plugin->dllName == dllName; }))
	{
		adminInterface->Print(std::format("{} is already loaded.", ToNarrow(dllName)));
		return;
	}

	const std::wstring path = L"./plugins/" + dllName;
	if (GetFileAttributesW(path.c_str()) == INVALID_FILE_ATTRIBUTES)
	{
		adminInterface->Fail(std::format("There is no plugin {}.", ToNarrow(dllName)));
		return;
	}

	const HMODULE dll = LoadLibraryW(path.c_str());
	if (!dll)
	{
		adminInterface->Fail(std::format("{} can't be loaded.", ToNarrow(dllName)));
		return;
	}

	const auto getPluginInfo = reinterpret_cast<ExportPluginInfoT>(GetProcAddress(dll, "ExportPluginInfo"));
	if (!getPluginInfo)
	{
		adminInterface->Fail(std::format("{} is not a plugin. It does not export ExportPluginInfo.", ToNarrow(dllName)));
		FreeLibrary(dll);
		return;
	}

	if (const auto problem = GetProblemWithVersion(dll, ToNarrow(dllName)); !problem.empty())
	{
		adminInterface->Fail(problem);
		FreeLibrary(dll);
		return;
	}

	auto info = std::make_shared<PluginInfo>();
	getPluginInfo(info.get());

	auto description = GetDescription(dll);
	if (const std::string problem = GetProblemWithPlugin(description, *info, ToNarrow(dllName), startup); !problem.empty())
	{
		adminInterface->Fail(problem);
		info.reset(); // it can have functions of the DLL
		FreeLibrary(dll);
		return;
	}

	auto plugin = std::make_shared<PluginData>(std::move(description));
	plugin->dllName = dllName;
	plugin->dll = dll;
	plugin->mayUnload = info->mayUnload_;
	plugin->resetCode = info->resetCode_;
	plugin->returnCode = info->returnCode_;
	plugin->timers = info->timers_;
	plugin->commands = info->commands_;
	plugin->adminCommands = info->adminCommands_;
	plugin->info = std::move(info);

	AddHooks(plugin, adminInterface);

	for (const auto* commands : {plugin->commands, plugin->adminCommands})
	{
		if (commands)
			CheckCommands(plugin->name, *commands, adminInterface);
	}

	plugins_.emplace_back(plugin);
	version_++;

	std::ranges::sort(plugins_, [](const std::shared_ptr<PluginData>& a, const std::shared_ptr<PluginData>& b) { return a->name < b->name; });

	adminInterface->Print(std::format("Plugin {} loaded ({})", plugin->shortName, ToNarrow(plugin->dllName)));
}

/**
 * @brief Finds the name of a plugin from its file.
 * @param file The file, with or without the folder and ".dll".
 * @return The name in lower case.
 */
static std::wstring ToPluginName(const std::filesystem::path& file)
{
	return ToLower(file.extension() == L".dll" ? file.stem().wstring() : file.filename().wstring());
}

/**
 * @brief Checks whether a plugin is in the list of the settings.
 * @param fileName The name of the DLL, with or without ".dll".
 * @return True if that is the case.
 */
static bool IsInSettings(const std::wstring& fileName)
{
	return std::ranges::any_of(FLHookConfig::GetConst()->plugins.plugins, [&](const auto& plugin) { return ToPluginName(plugin) == ToPluginName(fileName); });
}

/** @brief Checks whether a plugin is loaded when the server starts. */
bool PluginManager::IsLoadedOnStart(const std::wstring& fileName)
{
	// If all plugins are loaded, those in the settings are the exceptions
	return IsInSettings(fileName) != FLHookConfig::GetConst()->plugins.loadAllPlugins;
}

/** @brief Decides whether a plugin is loaded when the server starts, and saves the settings. */
void PluginManager::SetLoadedOnStart(const std::wstring& fileName, bool isLoaded)
{
	if (IsLoadedOnStart(fileName) == isLoaded)
		return;

	auto& plugins = FLHookConfig::Get()->plugins.plugins;
	if (IsInSettings(fileName))
		std::erase_if(plugins, [&](const auto& plugin) { return ToPluginName(plugin) == ToPluginName(fileName); });
	else
		plugins.push_back(ToNarrow(ToPluginName(fileName)));
	SaveSettings();
}

/** @brief Finds a plugin. */
std::shared_ptr<const PluginData> PluginManager::Find(const std::wstring& fileName) const
{
	const auto plugin = std::ranges::find_if(plugins_, [&](const auto& data) { return ToPluginName(data->dllName) == ToPluginName(fileName); });
	return plugin == plugins_.end() ? nullptr : *plugin;
}

/** @brief Loads all plugins in the folder that are not loaded yet. */
void PluginManager::LoadAll(bool startup, CCmds* adminInterface)
{
	WIN32_FIND_DATAW findData;
	HANDLE findPluginsHandle = FindFirstFileW(L"./plugins/*.dll", &findData);

	do
	{
		if (findPluginsHandle == INVALID_HANDLE_VALUE)
			break;

		if (startup && !IsLoadedOnStart(findData.cFileName))
			continue;

		Load(findData.cFileName, adminInterface, startup);

	} while (FindNextFileW(findPluginsHandle, &findData));
}

/** @brief Decides whether the plugin can be loaded and unloaded while the server is running. */
void PluginInfo::SetMayUnload(bool unload)
{
	mayUnload_ = unload;
}

/** @brief Sets a function that is called before the plugin is unloaded. */
void PluginInfo::SetBeforeUnload(void (*function)())
{
	beforeUnload_ = function;
}

/** @brief Decides whether FLHook sets the return code to its default before each call. */
void PluginInfo::SetAutoResetCode(bool reset)
{
	resetCode_ = reset;
}

/** @brief Tells FLHook where the plugin has its return code. */
void PluginInfo::SetReturnCode(ReturnCode* returnCode)
{
	returnCode_ = returnCode;
}

/** @brief Lets FLHook call a function of the plugin. */
void PluginInfo::AddHook(const PluginHook& hook)
{
	hooks_.push_back(hook);
}

/** @brief Adds commands for players. */
void PluginInfo::SetCommands(const std::vector<Command>* newCommands)
{
	commands_ = newCommands;
}

/** @brief Adds commands for admins. */
void PluginInfo::SetAdminCommands(const std::vector<Command>* newCommands)
{
	adminCommands_ = newCommands;
}

/** @brief Adds functions that are called again and again. */
void PluginInfo::SetTimers(const std::vector<Timer>* timers)
{
	timers_ = const_cast<std::vector<Timer>*>(timers);
}

/** @brief Lets the admins of the server change the settings in the window. */
void PluginInfo::SetSettings(const std::string& file, SettingInfo info)
{
	settingsFile_ = file;
	settings_ = std::move(info);
}
