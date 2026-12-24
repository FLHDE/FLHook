#include "Test.hpp"
#include "Features/PluginManager.hpp"

class Admin final : public CCmds
{
	void DoPrint(const std::string& text) override { lines.push_back(stows(text)); }

  public:
	Lines lines;
};

Lines RunAsAdmin(const std::wstring& command)
{
	Admin admin;
	admin.SetRightsByString("superadmin");
	admin.ExecuteCommandString(command);
	return admin.lines;
}

LoadedPlugin::LoadedPlugin(const std::string& name, const std::string& settings) : name_(name)
{
	std::filesystem::remove_all("config");
	std::filesystem::create_directory("config");
	if (!settings.empty())
		std::ofstream("config/" + name + ".json") << settings;

	Admin admin;
	PluginManager::i()->load(stows(name), &admin, true);
	CallPluginsAfter(HookedCall::FLHook__LoadSettings);
}

LoadedPlugin::~LoadedPlugin()
{
	(void)PluginManager::i()->unload(name_);
}
