#include "Global.hpp"

std::string FLHookConfig::File()
{
	return "FLHook.json";
}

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

	auto newConfig = std::make_unique<FLHookConfig>(config);
	FLHookConfig::i(&newConfig);
}

void SaveSettings()
{
	Serializer::SaveToJson(*FLHookConfig::i());
}

SettingInfo DescribeSettings()
{
	return Serializer::Describe<FLHookConfig>();
}
