#include "Global.hpp"
#include "Hooks/Install.hpp"

/** @brief Finds the file that the object belongs in. */
std::string FLHookConfig::File()
{
	return "FLHook.json";
}

/** @brief Reads the settings of FLHook. */
void LoadSettings()
{
	auto config = Serializer::JsonToObject<FLHookConfig>();

	if (!config.socket.encryptionKey.empty())
	{
		config.socket.blowfish = std::make_shared<BLOWFISH_CTX>();
		Blowfish_Init(config.socket.blowfish.get(),
		    reinterpret_cast<unsigned char*>(config.socket.encryptionKey.data()),
		    static_cast<int>(config.socket.encryptionKey.length()));
	}

	config.general.noPVPSystemsHashed.clear();
	for (const auto& system : config.general.noPVPSystems)
	{
		uint systemId = 0;
		pub::GetSystemID(systemId, system.c_str());
		config.general.noPVPSystemsHashed.emplace_back(systemId);
	}

	config.general.noBeamBasesHashed = CreateIDs(config.general.noBeamBases);

	FLHookConfig::Replace(std::make_unique<FLHookConfig>(config));
	if (CoreGlobals::GetConst()->flhookReady) // the game isn't there yet when the settings are read for the first time
		WriteSettingsToGame();
}

/** @brief Writes what plugins or admins have changed to FLHook.json. */
void SaveSettings()
{
	Serializer::SaveToJson(*FLHookConfig::Get());
}

/** @brief Describes the settings of FLHook. */
SettingInfo DescribeSettings()
{
	return Serializer::Describe<FLHookConfig>();
}
