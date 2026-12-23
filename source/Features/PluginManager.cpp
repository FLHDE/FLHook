#include "Global.hpp"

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

void PluginCommunicator::AddListener(const std::string& plugin, EventSubscription event)
{
	this->listeners[plugin] = event;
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
		const uint hookId = uint(hook.targetFunction_) * uint(magic_enum::enum_count<HookStep>()) + uint(hook.step_);
		auto& list = pluginHooks_[hookId];

		std::erase_if(list, [dllAddr](const PluginHookData& x) { return x.plugin->dll == dllAddr; });
	}

	plugins_.erase(pluginIterator);

	FreeLibrary(dllAddr);
	return unloadedPluginDll;
}

void PluginManager::unloadAll()
{
	clearData(true);
}

void PluginManager::load(const std::wstring& fileName, CCmds* adminInterface, bool startup)
{
	std::wstring dllName = fileName;
	if (dllName.find(L".dll") == std::string::npos)
		dllName.append(L".dll");

	for (const auto& plugin : plugins_)
	{
		if (plugin->dllName == dllName)
		{
			adminInterface->Print(std::format("Plugin {} already loaded, skipping\n", wstos(plugin->dllName)));
			return;
		}
	}

	std::wstring pathToDLL = L"./plugins/" + dllName;

	FILE* fp = nullptr;
	_wfopen_s(&fp, pathToDLL.c_str(), L"r");
	if (!fp)
	{
		adminInterface->Print(std::format("ERR plugin {} not found", wstos(dllName)));
		return;
	}
	fclose(fp);

	auto plugin = std::make_shared<PluginData>();
	plugin->dllName = dllName;
	plugin->dll = LoadLibraryW(pathToDLL.c_str());

	if (!plugin->dll)
	{
		adminInterface->Print(std::format("ERR can't load plugin DLL {}", wstos(plugin->dllName)));
		return;
	}

	auto getPluginInfo = reinterpret_cast<ExportPluginInfoT>(GetProcAddress(plugin->dll, "ExportPluginInfo"));

	if (!getPluginInfo)
	{
		adminInterface->Print(std::format("ERR could not read plugin info (ExportPluginInfo not exported?) for {}", wstos(plugin->dllName)));
		FreeLibrary(plugin->dll);
		return;
	}

	auto pi = std::make_shared<PluginInfo>();
	getPluginInfo(pi.get());

	if (pi->versionMinor_ == PluginMinorVersion::UNDEFINED || pi->versionMajor_ == PluginMajorVersion::UNDEFINED)
	{
		adminInterface->Print(std::format("ERR plugin {} does not have defined API version. Unloading.", wstos(plugin->dllName)));
		FreeLibrary(plugin->dll);
		return;
	}

	if (pi->versionMajor_ != CurrentMajorVersion)
	{
		adminInterface->Print(std::format("ERR incompatible plugin API (major) version for {}: expected {}, got {}",
		    wstos(plugin->dllName),
		    (int)CurrentMajorVersion,
		    (int)pi->versionMajor_));
		FreeLibrary(plugin->dll);
		return;
	}

	if ((int)pi->versionMinor_ > (int)CurrentMinorVersion)
	{
		adminInterface->Print(std::format("ERR incompatible plugin API (minor) version for {}: expected {} or lower, got {}",
		    wstos(plugin->dllName),
		    (int)CurrentMinorVersion,
		    (int)pi->versionMinor_));
		FreeLibrary(plugin->dll);
		return;
	}

	if (int(pi->versionMinor_) != (int)CurrentMinorVersion)
	{
		adminInterface->Print(std::format(
		    "Warning, incompatible plugin API version for {}: expected {}, got {}", wstos(plugin->dllName), (int)CurrentMinorVersion, (int)pi->versionMinor_));
		adminInterface->Print("Processing will continue, but plugin should be considered unstable.");
	}

	if (pi->shortName_.empty() || pi->name_.empty())
	{
		adminInterface->Print(std::format("ERR missing name/short name for {}", wstos(plugin->dllName)));
		FreeLibrary(plugin->dll);
		return;
	}

	if (pi->returnCode_ == nullptr)
	{
		adminInterface->Print(std::format("ERR missing return code pointer {}", wstos(plugin->dllName)));
		FreeLibrary(plugin->dll);
		return;
	}

	plugin->mayUnload = pi->mayUnload_;
	plugin->name = pi->name_;
	plugin->shortName = pi->shortName_;
	plugin->resetCode = pi->resetCode_;
	plugin->returnCode = pi->returnCode_;

	// plugins that may not unload are interpreted as crucial plugins that can
	// also not be loaded after FLServer startup
	if (!plugin->mayUnload && !startup)
	{
		adminInterface->Print(std::format("ERR could not load plugin {}: plugin cannot be unloaded, need server restart to load", wstos(plugin->dllName)));
		FreeLibrary(plugin->dll);
		return;
	}

	for (const auto& hook : pi->hooks_)
	{
		if (!hook.hookFunction_)
		{
			adminInterface->Print(
			    std::format("ERR could not load function. has step {} of plugin {}", magic_enum::enum_name(hook.step_), wstos(plugin->dllName)));
			continue;
		}

		if (!HasStep(hook.targetFunction_, hook.step_))
		{
			adminInterface->Print(std::format("ERR could not bind function. plugin: {}, step not available", wstos(plugin->dllName)));
			continue;
		}
		uint hookId = uint(hook.targetFunction_) * uint(magic_enum::enum_count<HookStep>()) + uint(hook.step_);
		auto& list = pluginHooks_[hookId];
		PluginHookData data = {hook.targetFunction_, hook.hookFunction_, hook.step_, hook.priority_, plugin};
		list.emplace_back(std::move(data));
	}

	plugin->timers = pi->timers_;
	plugin->commands = pi->commands_;
	plugin->adminCommands = pi->adminCommands_;

	for (const auto* commands : {plugin->commands, plugin->adminCommands})
	{
		if (commands)
			CheckCommands(plugin->name, *commands, adminInterface);
	}

	plugin->pInfo = std::move(pi);
	plugins_.emplace_back(plugin);

	std::ranges::sort(plugins_, [](const std::shared_ptr<PluginData>& a, const std::shared_ptr<PluginData>& b) { return a->name < b->name; });

	adminInterface->Print(std::format("Plugin {} loaded ({})", plugin->shortName, wstos(plugin->dllName)));
}

void PluginManager::loadAll(bool startup, CCmds* adminInterface)
{
	WIN32_FIND_DATAW findData;
	HANDLE findPluginsHandle = FindFirstFileW(L"./plugins/*.dll", &findData);

	const auto toName = [](const std::filesystem::path& file) {
		return ToLower(file.stem().wstring());
	};

	do
	{
		if (findPluginsHandle == INVALID_HANDLE_VALUE)
			break;

		// When all plugins are loaded on startup, the configured ones are those to leave out.
		if (startup &&
		    std::ranges::any_of(FLHookConfig::c()->plugins.plugins, [&](const auto& plugin) { return toName(plugin) == toName(findData.cFileName); }))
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
