#include "Test.hpp"
#include "Features/PluginManager.hpp"

/** @brief The admin who loads and unloads the plugins. */
class Admin final : public CCmds
{
	bool isProgram_;

	void DoPrint(const std::string& text) override { lines.push_back(stows(text)); }
	bool IsProgram() override { return isProgram_; }

  public:
	Lines lines;

	explicit Admin(bool isProgram) : isProgram_(isProgram) { SetRightsByString("superadmin"); }
};

Lines RunAsAdmin(const std::wstring& command)
{
	Admin admin(false);
	admin.ExecuteCommandString(command);
	return admin.lines;
}

Lines RunAsProgram(const std::wstring& command)
{
	Admin admin(true);
	admin.ExecuteCommandString(command);
	return admin.lines;
}

static int loadedPlugins = 0;

LoadedPlugin::LoadedPlugin(const std::string& name, const std::string& settings) : name_(name)
{
	if (loadedPlugins++ == 0)
		std::filesystem::remove_all("config");
	std::filesystem::create_directory("config");
	if (!settings.empty())
		std::ofstream("config/" + name + ".json") << settings;

	Admin admin(false);
	PluginManager::i()->load(stows(name), &admin, true);
	const bool isStillLoaded = admin.lines == Lines {std::format(L"{}.dll is already loaded.", stows(name))}; // some can't be unloaded
	CHECK((isStillLoaded || admin.lines == Lines {std::format(L"Plugin {} loaded ({}.dll)", stows(name), stows(name))}));
	CallPluginsAfter(HookedCall::FLHook__LoadSettings);
}

Lines LoadedPlugin::ChangeSettings(const std::string& settings) const
{
	std::ofstream("config/" + name_ + ".json") << settings;
	return RunAsAdmin(L"reloadplugin " + stows(name_));
}

LoadedPlugin::~LoadedPlugin()
{
	(void)PluginManager::i()->unload(name_);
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
