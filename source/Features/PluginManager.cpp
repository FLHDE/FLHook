#include "Global.hpp"
#include "Features/Commands.hpp"

using ExportPluginInfoT = void (*)(PluginInfo*);

// Map of plugins to their relative communicators, if they have any.
static std::map<std::string, PluginCommunicator*> pluginCommunicators;
void PluginCommunicator::ExportPluginCommunicator(PluginCommunicator* communicator)
{
	pluginCommunicators[communicator->plugin] = communicator;
}

void PluginCommunicator::Dispatch(int id, void* dataPack) const
{
	for (const auto& i : listeners)
	{
		i.second(id, dataPack);
	}
}

void PluginCommunicator::AddListener(const std::string& listener, EventSubscription event)
{
	listeners[listener] = event;
}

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

void PluginManager::clearData(bool free)
{
	if (free)
	{
		for (const auto& p : plugins_)
			if (p->mayUnload)
				FreeLibrary(p->dll);
	}
	plugins_.clear();

	for (auto& p : pluginHooks_)
		p.clear();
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

static bool HasStep(HookedCall call, HookStep step)
{
	if (step == HookStep::After)
		return std::ranges::find(hooksWithoutAfter, call) == std::end(hooksWithoutAfter);

	return call != HookedCall::IEngine__CShip__Init; // There is nothing to see before the ship is created
}

PluginManager::PluginManager()
{
	clearData(false);
}

PluginManager::~PluginManager()
{
	clearData(false);
}

cpp::result<std::wstring, Error> PluginManager::unload(const std::string& name)
{
	const auto pluginIterator = std::ranges::find_if(plugins_, [&name](const std::shared_ptr<PluginData>& data) { return name == data->shortName; });

	if (pluginIterator == end())
		return cpp::fail(Error::PluginNotFound);

	// Still needed after erase()
	const auto plugin = *pluginIterator; // NOLINT(performance-unnecessary-copy-initialization)

	if (!plugin->mayUnload)
	{
		Console::ConWarn("Plugin may not be unloaded.");
		return {};
	}

	HMODULE dllAddr = plugin->dll;

	std::wstring unloadedPluginDll = plugin->dllName;
	Console::ConPrint(std::format("Unloading {} ({})", plugin->name, wstos(plugin->dllName)));

	for (const auto& hook : plugin->pInfo->hooks_)
	{
		auto& list = pluginHooks_[GetHookIndex(hook.targetFunction_, hook.step_)];

		std::erase_if(list, [dllAddr](const PluginHookData& x) { return x.plugin->dll == dllAddr; });
	}

	plugins_.erase(pluginIterator);
	version_++;

	FreeLibrary(dllAddr);
	return unloadedPluginDll;
}

void PluginManager::unloadAll()
{
	clearData(true);
}

/// Returns why the plugin can't be used, or an empty text.
static std::string GetProblemWithPlugin(const PluginInfo& info, const std::string& dllName, bool startup)
{
	if (info.versionMinor_ == PluginMinorVersion::UNDEFINED || info.versionMajor_ == PluginMajorVersion::UNDEFINED)
		return std::format("{} does not tell for which version of FLHook it was made.", dllName);

	if (info.versionMajor_ != CurrentMajorVersion)
		return std::format("{} was made for another version of FLHook. It has the plugin version {}, but has to have {}.",
		    dllName,
		    magic_enum::enum_integer(info.versionMajor_),
		    magic_enum::enum_integer(CurrentMajorVersion));

	if (info.versionMinor_ > CurrentMinorVersion)
		return std::format("{} was made for a newer version of FLHook. It has the plugin version {}, but this FLHook only knows those up to {}.",
		    dllName,
		    magic_enum::enum_integer(info.versionMinor_),
		    magic_enum::enum_integer(CurrentMinorVersion));

	if (info.shortName_.empty() || info.name_.empty())
		return std::format("{} has no name or no short name.", dllName);

	if (!info.returnCode_)
		return std::format("{} has no return code.", dllName);

	// plugins that may not unload are interpreted as crucial plugins that can
	// also not be loaded after FLServer startup
	if (!info.mayUnload_ && !startup)
		return std::format("{} can only be loaded when the server starts.", dllName);

	return "";
}

void PluginManager::addHooks(const std::shared_ptr<PluginData>& plugin, CCmds* adminInterface)
{
	for (const auto& hook : plugin->pInfo->hooks_)
	{
		if (!hook.hookFunction_)
		{
			adminInterface->Fail(std::format("{} has a hook without a function: {}", wstos(plugin->dllName), magic_enum::enum_name(hook.targetFunction_)));
		}
		else if (!HasStep(hook.targetFunction_, hook.step_))
		{
			adminInterface->Fail(std::format("{} has a hook for a step that does not exist: {} of {}",
			    wstos(plugin->dllName),
			    magic_enum::enum_name(hook.step_),
			    magic_enum::enum_name(hook.targetFunction_)));
		}
		else
		{
			pluginHooks_[GetHookIndex(hook.targetFunction_, hook.step_)].push_back(
			    {hook.targetFunction_, hook.hookFunction_, hook.step_, hook.priority_, plugin});
		}
	}
}

void PluginManager::load(const std::wstring& fileName, CCmds* adminInterface, bool startup)
{
	std::wstring dllName = fileName;
	if (dllName.find(L".dll") == std::string::npos)
		dllName.append(L".dll");

	if (std::ranges::any_of(plugins_, [&dllName](const auto& plugin) { return plugin->dllName == dllName; }))
	{
		adminInterface->Print(std::format("{} is already loaded.", wstos(dllName)));
		return;
	}

	const std::wstring pathToDLL = L"./plugins/" + dllName;
	if (GetFileAttributesW(pathToDLL.c_str()) == INVALID_FILE_ATTRIBUTES)
	{
		adminInterface->Fail(std::format("There is no plugin {}.", wstos(dllName)));
		return;
	}

	const HMODULE dll = LoadLibraryW(pathToDLL.c_str());
	if (!dll)
	{
		adminInterface->Fail(std::format("{} can't be loaded.", wstos(dllName)));
		return;
	}

	const auto getPluginInfo = reinterpret_cast<ExportPluginInfoT>(GetProcAddress(dll, "ExportPluginInfo"));
	if (!getPluginInfo)
	{
		adminInterface->Fail(std::format("{} is not a plugin. It does not export ExportPluginInfo.", wstos(dllName)));
		FreeLibrary(dll);
		return;
	}

	auto pi = std::make_shared<PluginInfo>();
	getPluginInfo(pi.get());

	if (const std::string problem = GetProblemWithPlugin(*pi, wstos(dllName), startup); !problem.empty())
	{
		adminInterface->Fail(problem);
		pi.reset(); // it can have functions of the DLL
		FreeLibrary(dll);
		return;
	}

	if (pi->versionMinor_ != CurrentMinorVersion)
	{
		adminInterface->Print(std::format("Warning, incompatible plugin API version for {}: expected {}, got {}",
		    wstos(dllName),
		    magic_enum::enum_integer(CurrentMinorVersion),
		    magic_enum::enum_integer(pi->versionMinor_)));
		adminInterface->Print("Processing will continue, but plugin should be considered unstable.");
	}

	auto plugin = std::make_shared<PluginData>();
	plugin->dllName = dllName;
	plugin->dll = dll;
	plugin->mayUnload = pi->mayUnload_;
	plugin->name = pi->name_;
	plugin->shortName = pi->shortName_;
	plugin->resetCode = pi->resetCode_;
	plugin->returnCode = pi->returnCode_;
	plugin->timers = pi->timers_;
	plugin->commands = pi->commands_;
	plugin->adminCommands = pi->adminCommands_;
	plugin->pInfo = std::move(pi);

	addHooks(plugin, adminInterface);

	for (const auto* commands : {plugin->commands, plugin->adminCommands})
	{
		if (commands)
			CheckCommands(plugin->name, *commands, adminInterface);
	}

	plugins_.emplace_back(plugin);
	version_++;

	std::ranges::sort(plugins_, [](const std::shared_ptr<PluginData>& a, const std::shared_ptr<PluginData>& b) { return a->name < b->name; });

	adminInterface->Print(std::format("Plugin {} loaded ({})", plugin->shortName, wstos(plugin->dllName)));
}

//! Returns the name of a file without the folder and ".dll".
static std::wstring ToPluginName(const std::filesystem::path& file)
{
	return ToLower(file.extension() == L".dll" ? file.stem().wstring() : file.filename().wstring());
}

static bool IsInSettings(const std::wstring& fileName)
{
	return std::ranges::any_of(FLHookConfig::c()->plugins.plugins, [&](const auto& plugin) { return ToPluginName(plugin) == ToPluginName(fileName); });
}

bool PluginManager::isLoadedOnStart(const std::wstring& fileName)
{
	// When all plugins are loaded on startup, the configured ones are those to leave out.
	return IsInSettings(fileName) != FLHookConfig::c()->plugins.loadAllPlugins;
}

void PluginManager::setLoadedOnStart(const std::wstring& fileName, bool isLoaded)
{
	if (isLoadedOnStart(fileName) == isLoaded)
		return;

	auto& plugins = FLHookConfig::i()->plugins.plugins;
	if (IsInSettings(fileName))
		std::erase_if(plugins, [&](const auto& plugin) { return ToPluginName(plugin) == ToPluginName(fileName); });
	else
		plugins.push_back(wstos(ToPluginName(fileName)));
	SaveSettings();
}

std::shared_ptr<const PluginData> PluginManager::find(const std::wstring& fileName) const
{
	const auto plugin = std::ranges::find_if(plugins_, [&](const auto& data) { return ToPluginName(data->dllName) == ToPluginName(fileName); });
	return plugin == plugins_.end() ? nullptr : *plugin;
}

void PluginManager::loadAll(bool startup, CCmds* adminInterface)
{
	WIN32_FIND_DATAW findData;
	HANDLE findPluginsHandle = FindFirstFileW(L"./plugins/*.dll", &findData);

	do
	{
		if (findPluginsHandle == INVALID_HANDLE_VALUE)
			break;

		if (startup && !isLoadedOnStart(findData.cFileName))
			continue;

		load(findData.cFileName, adminInterface, startup);

	} while (FindNextFileW(findPluginsHandle, &findData));
}

void PluginInfo::versionMajor(PluginMajorVersion version)
{
	versionMajor_ = version;
}

void PluginInfo::versionMinor(PluginMinorVersion version)
{
	versionMinor_ = version;
}

void PluginInfo::name(const char* name)
{
	name_ = name;
}

void PluginInfo::shortName(const char* shortName)
{
	shortName_ = shortName;
}

void PluginInfo::mayUnload(bool unload)
{
	mayUnload_ = unload;
}

void PluginInfo::autoResetCode(bool reset)
{
	resetCode_ = reset;
}

void PluginInfo::returnCode(ReturnCode* returnCode)
{
	returnCode_ = returnCode;
}

void PluginInfo::addHook(const PluginHook& hook)
{
	hooks_.push_back(hook);
}

void PluginInfo::commands(const std::vector<Command>* cmds)
{
	commands_ = cmds;
}

void PluginInfo::adminCommands(const std::vector<Command>* cmds)
{
	adminCommands_ = cmds;
}

void PluginInfo::timers(const std::vector<Timer>* timers)
{
	timers_ = const_cast<std::vector<Timer>*>(timers);
}

void PluginInfo::settings(const std::string& file, SettingInfo info)
{
	settingsFile_ = file;
	settings_ = std::move(info);
}
