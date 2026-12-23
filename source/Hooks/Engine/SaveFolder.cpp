#include "Hooks/Engine/Engine.hpp"

static std::string saveFolder;

bool IEngineHook::GetSaveFolder(char* path)
{
	memcpy(path, saveFolder.c_str(), saveFolder.size() + 1);
	return true;
}

void IEngineHook::FindSaveFolder()
{
	INI_Reader ini;
	ini.open("dacom.ini", false);
	ini.find_header("DACOM");

	saveFolder = ExpandEnvironmentVariables(std::string(R"(%UserProfile%\My Documents\My Games\Freelancer)"));
	while (ini.read_value())
	{
		if (ini.is_value("SavePath"))
			saveFolder = ExpandEnvironmentVariables(std::string(ini.get_value_string()));
	}

	try
	{
		if (saveFolder.empty())
			throw std::runtime_error("SavePath was not defined, but INI key existed within dacom.ini");

		std::filesystem::create_directories(saveFolder);
	}
	catch (const std::exception& ex)
	{
		MessageBox(GetFLServerHwnd(), ex.what(), "Unable to handle SavePath", MB_ICONERROR);
	}
}
