#include "Test.hpp"
#include "Features/PluginManager.hpp"

/** @brief The admin who loads and unloads the plugins. */
class Admin final : public CCmds
{
	bool isProgram_;

	void DoPrint(const std::string& text) override { lines.push_back(ToWide(text)); }
	bool IsProgram() override { return isProgram_; }

  public:
	Lines lines;

	explicit Admin(bool isProgram) : isProgram_(isProgram) { SetRightsByString("superadmin"); }
};

/** @brief Runs an admin command. */
Lines RunAsAdmin(const std::wstring& command)
{
	Admin admin(false);
	admin.ExecuteCommandString(command);
	return admin.lines;
}

/** @brief Runs an admin command for a program on the admin socket. */
Lines RunAsProgram(const std::wstring& command)
{
	Admin admin(true);
	admin.ExecuteCommandString(command);
	return admin.lines;
}

static int loadedPlugins = 0;

/** @brief Loads a plugin. */
LoadedPlugin::LoadedPlugin(const std::string& name, const std::string& settings) : name_(name)
{
	if (loadedPlugins++ == 0)
		std::filesystem::remove_all("config");
	std::filesystem::create_directory("config");
	if (!settings.empty())
		std::ofstream("config/" + name + ".json") << settings;

	Admin admin(false);
	PluginManager::Get()->Load(ToWide(name), &admin, true);
	const bool isStillLoaded = admin.lines == Lines {std::format(L"{}.dll is already loaded.", ToWide(name))}; // some can't be unloaded
	CHECK((isStillLoaded || admin.lines == Lines {std::format(L"Plugin {} loaded ({}.dll)", ToWide(name), ToWide(name))}));
	CallPluginsAfter(HookedCall::FLHook__LoadSettings);
}

/** @brief Changes the settings, and lets the plugin read them again. */
Lines LoadedPlugin::ChangeSettings(const std::string& settings) const
{
	std::ofstream("config/" + name_ + ".json") << settings;
	return RunAsAdmin(L"reloadplugin " + ToWide(name_));
}

LoadedPlugin::~LoadedPlugin()
{
	(void)PluginManager::Get()->Unload(name_);
	loadedPlugins--;
}

TEST_CASE("The plugins that are loaded by default exist")
{
	for (const auto& plugin : FLHookConfig::Plugins().plugins)
	{
		INFO(plugin);
		CHECK(std::filesystem::exists("plugins/" + plugin + ".dll"));
	}
}

static bool isUnloaded = false;

TEST_CASE("Plugins can do something before they are unloaded")
{
	{
		const LoadedPlugin plugin("template");
		for (const auto& data : *PluginManager::Get())
			data->info->SetBeforeUnload(+[] { isUnloaded = true; });
		CHECK_FALSE(isUnloaded);
	}
	CHECK(isUnloaded);
}

static std::string calledHooks;

/** @brief A function of a plugin that writes down that it was called. */
template<char Name>
static void WriteDownCall()
{
	calledHooks += Name;
}

TEST_CASE("Plugins with a higher priority are called first, all others in the order in which they were loaded")
{
	using enum HookedCall;
	using enum HookStep;
	const auto info = std::make_shared<PluginInfo>();
	info->AddHook(FLHook__LoadSettings, &WriteDownCall<'a'>, After);
	info->AddHook(FLHook__LoadSettings, &WriteDownCall<'b'>, After, -1);
	info->AddHook(FLHook__LoadSettings, &WriteDownCall<'c'>, After);
	info->AddHook(FLHook__LoadSettings, &WriteDownCall<'d'>, After, 5);
	info->AddHook(FLHook__LoadSettings, &WriteDownCall<'e'>, After);

	auto returnCode = ReturnCode::Default;
	const auto plugin = std::make_shared<PluginData>();
	plugin->returnCode = &returnCode;
	plugin->info = info;

	Admin admin(false);
	PluginManager manager; // one of its own, because the plugins of the server should not notice this
	manager.AddHooks(plugin, &admin);
	CHECK(admin.lines.empty());

	calledHooks.clear();
	bool skipFunctionCall = false;
	manager.CallPlugins<void>(FLHook__LoadSettings, After, skipFunctionCall);
	CHECK(calledHooks == "daceb");
}
