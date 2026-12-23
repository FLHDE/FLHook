#include "Global.hpp"

namespace
{
	struct RenamedPlugin
	{
		// The name that the DLL, the settings and the plugin itself have now
		std::string_view name;
		std::string_view oldDll;
		std::string_view oldSettings;
	};

	// Servers that were set up with version 4.0.33 or earlier have these names in FLHook.json and in the config and plugins folders.
	constexpr auto renamedPlugins = std::to_array<RenamedPlugin>({
	    {"bank", "cash_manager", "cash_manager"},
	    {"bounty_hunt", "bountyhunt", "bountyhunt"},
	    {"character_restarts", "restarts", "restarts"},
	    {"chat", "message", "message"},
	    {"connection_monitor", "condata", "condata"},
	    {"crash_catcher", "crash_catcher", "crashcatcher"},
	    {"death_penalty", "deathpenalty", "deathpenalty"},
	    {"event_missions", "event", "event"},
	    {"kill_tracker", "kill_tracker", "killtracker"},
	    {"login_sound", "sound_manager", "sound_manager"},
	    {"loot_tables", "loottables", "loottables"},
	    {"mining_control", "minecontrol", "mine_control"},
	    {"npc_control", "npc", "npc"},
	    {"purchase_restrictions", "purchase_restrictions", "purchaseRestrictions"},
	    {"server_status", "stats", "stats"},
	    {"ship_lights", "lightcontrol", "light_control"},
	    {"solar_control", "solar", "solar"},
	    {"spin_protection", "npc_spin_protection", "npc_spin_protection"},
	    {"startup_solars", "advanced_startup_solars", "advanced_startup_solars"},
	    {"system_sensor", "system_sensor", "systemSensor"},
	});

	// File names are not case sensitive, so neither is this
	std::string RemoveDllExtension(const std::string& fileName)
	{
		auto name = ToLower(fileName);
		if (name.ends_with(".dll"))
			name.erase(name.size() - 4);
		return name;
	}

	// Has to happen before the plugin is loaded, otherwise it finds no settings and creates new ones
	void RenameSettings(const std::string& pluginName)
	{
		const auto plugin = std::ranges::find(renamedPlugins, pluginName, &RenamedPlugin::name);
		if (plugin == renamedPlugins.end())
			return;

		const auto oldPath = std::format("config/{}.json", plugin->oldSettings);
		const auto newPath = std::format("config/{}.json", plugin->name);

		std::error_code ec;
		if (!std::filesystem::exists(oldPath, ec) || std::filesystem::exists(newPath, ec))
			return;

		std::filesystem::rename(oldPath, newPath, ec);
		if (ec)
			Console::ConErr(
			    std::format("Unable to rename {} to {} ({}). The plugin starts with default settings. To get yours back, stop the server and replace "
			                "the new file with the old one.",
			        oldPath,
			        newPath,
			        ec.message()));
		else
			Console::ConInfo(std::format("{} has been renamed to {}", oldPath, newPath));
	}
} // namespace

std::optional<std::string> PluginManager::currentName(const std::string& oldName)
{
	const auto name = RemoveDllExtension(oldName);
	const auto plugin = std::ranges::find(renamedPlugins, name, &RenamedPlugin::oldDll);
	if (plugin == renamedPlugins.end() || plugin->name == name)
		return std::nullopt;

	// Without the new DLL, this is either a plugin that has not been updated yet or somebody else's plugin with the same name
	std::error_code ec;
	if (!std::filesystem::exists(std::format("plugins/{}.dll", plugin->name), ec))
		return std::nullopt;

	return std::string(plugin->name);
}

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

void PluginCommunicator::AddListener(const std::string plugin, EventSubscription event)
{
	this->listeners[plugin] = event;
}

PluginCommunicator* PluginCommunicator::ImportPluginCommunicator(const std::string plugin, PluginCommunicator::EventSubscription subscription)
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

PluginManager::PluginManager()
{
	clearData(false);
	setupProps();
}

PluginManager::~PluginManager()
{
	clearData(false);
}

cpp::result<std::wstring, Error> PluginManager::unload(const std::string& shortName)
{
	const auto name = currentName(shortName).value_or(shortName);
	const auto pluginIterator = std::ranges::find_if(plugins_, [&name](const std::shared_ptr<PluginData> data) { return name == data->shortName; });

	if (pluginIterator == end())
		return cpp::fail(Error::PluginNotFound);

	const auto plugin = *pluginIterator;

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
	if (const auto newName = currentName(wstos(fileName)))
	{
		adminInterface->Print(std::format("The plugin {} is now called {}", wstos(fileName), *newName));
		dllName = stows(*newName);
	}

	if (dllName.find(L".dll") == std::string::npos)
		dllName.append(L".dll");

	for (const auto& plugin : plugins_)
	{
		if (plugin->dllName == dllName)
			return adminInterface->Print(std::format("Plugin {} already loaded, skipping\n", wstos(plugin->dllName)));
	}

	std::wstring pathToDLL = L"./plugins/" + dllName;

	FILE* fp;
	_wfopen_s(&fp, pathToDLL.c_str(), L"r");
	if (!fp)
		return adminInterface->Print(std::format("ERR plugin {} not found", wstos(dllName)));
	fclose(fp);

	RenameSettings(RemoveDllExtension(wstos(dllName)));

	auto plugin = std::make_shared<PluginData>();
	plugin->dllName = dllName;
	plugin->dll = LoadLibraryW(pathToDLL.c_str());

	if (!plugin->dll)
		return adminInterface->Print(std::format("ERR can't load plugin DLL {}", wstos(plugin->dllName)));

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

		if (const auto& targetHookProps = hookProps_[hook.targetFunction_]; !targetHookProps.matches(hook.step_))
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

	plugin->pInfo = std::move(pi);
	plugins_.emplace_back(plugin);

	std::ranges::sort(plugins_, [](const std::shared_ptr<PluginData> a, std::shared_ptr<PluginData> b) { return a->name < b->name; });

	adminInterface->Print(std::format("Plugin {} loaded ({})", plugin->shortName, wstos(plugin->dllName)));
}

void PluginManager::loadAll(bool startup, CCmds* adminInterface)
{
	WIN32_FIND_DATAW findData;
	HANDLE findPluginsHandle = FindFirstFileW(L"./plugins/*.dll", &findData);

	do
	{
		if (findPluginsHandle == INVALID_HANDLE_VALUE)
			break;

		// Both files would run the same plugin twice
		const auto fileName = wstos(findData.cFileName);
		if (const auto newName = currentName(fileName))
		{
			adminInterface->Print(std::format("Skipping {} because this plugin is now called {}. You can delete plugins/{}.", fileName, *newName, fileName));
			continue;
		}

		load(findData.cFileName, adminInterface, startup);

	} while (FindNextFileW(findPluginsHandle, &findData));
}

void PluginManager::setProps(HookedCall c, bool before, bool after)
{
	hookProps_[c] = {before, after};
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

void PluginInfo::commands(const std::vector<UserCommand>* cmds)
{
	commands_ = const_cast<std::vector<UserCommand>*>(cmds);
}

void PluginInfo::timers(const std::vector<Timer>* timers)
{
	timers_ = const_cast<std::vector<Timer>*>(timers);
}
