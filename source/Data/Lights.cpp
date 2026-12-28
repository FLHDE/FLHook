#include "Global.hpp"

// The values of a light in the files of the game
constexpr std::pair<const char*, float Light::*> NUMBERS[] = {
    {"bulb_size", &Light::bulbSize}, {"glow_size", &Light::glowSize}, {"avg_delay", &Light::delay}, {"intensity", &Light::intensity}};
constexpr std::pair<const char*, Vector Light::*> COLORS[] = {{"color", &Light::color}, {"min_color", &Light::minColor}, {"glow_color", &Light::glowColor}};
constexpr std::pair<const char*, bool Light::*> SWITCHES[] = {{"always_on", &Light::alwaysOn}, {"docking_light", &Light::dockingLight}};

/**
 * @brief Reads one value of a light.
 * @param ini The open INI file.
 * @param light The light.
 */
static void ReadValue(INI_Reader& ini, Light& light)
{
	for (const auto& [name, member] : NUMBERS)
		if (ini.is_value(name))
			light.*member = ini.get_value_float(0);

	for (const auto& [name, member] : COLORS)
		if (ini.is_value(name))
			light.*member = ini.get_vector();

	for (const auto& [name, member] : SWITCHES)
		if (ini.is_value(name))
			light.*member = ini.get_value_bool(0);

	if (ini.is_value("nickname"))
	{
		light.nickname = ini.get_value_string();
		light.archId = CreateID(light.nickname.c_str());
	}
	else if (ini.is_value("flare_cone"))
	{
		light.flareConeMin = ini.get_value_float(0);
		light.flareConeMax = ini.get_value_float(1);
	}
	else if (ini.is_value("lightsource_cone"))
	{
		light.lightSourceCone = ini.get_value_int(0);
	}
	else if (ini.is_value("blink_duration"))
	{
		light.blinks = true;
		light.blinkDuration = ini.get_value_float(0);
	}
}

/**
 * @brief Reads a light.
 * @param ini The open INI file.
 * @param lights The lights so far, because a light can take over the values of another one.
 * @return The light.
 */
static Light ReadLight(INI_Reader& ini, const std::map<EquipId, Light>& lights)
{
	Light light;
	while (ini.read_value())
	{
		if (!ini.is_value("inherit"))
		{
			ReadValue(ini, light);
			continue;
		}

		// Take over everything from the other light except the name
		if (const auto other = lights.find(CreateID(ini.get_value_string())); other != lights.end())
		{
			const auto [nickname, archId] = std::pair(light.nickname, light.archId);
			light = other->second;
			light.nickname = nickname;
			light.archId = archId;
		}
	}
	return light;
}

/** @brief Reads all lights of the game. */
void DataManager::LoadLights()
{
	INI_Reader ini;
	if (!ini.open("freelancer.ini", false))
		return;

	std::vector<std::string> equipmentFiles;

	ini.find_header("Data");
	while (ini.read_value())
	{
		if (ini.is_value("equipment"))
			equipmentFiles.emplace_back(ini.get_value_string());
	}
	ini.close();

	for (const auto& file : equipmentFiles)
	{
		if (!ini.open(GetPath(file).c_str(), false))
			continue;

		while (ini.read_header())
		{
			if (!ini.is_header("Light"))
				continue;

			if (const auto light = ReadLight(ini, lights); !light.nickname.empty())
				lights[light.archId] = light;
		}
		ini.close();
	}

	Console::ConInfo(std::format("Loaded {} Lights.", lights.size()));
}

/** @brief All lights of the game. */
const std::map<EquipId, Light>& DataManager::GetLights() const
{
	return lights;
}

/** @brief Finds a light. */
cpp::result<const Light&, Error> DataManager::FindLightByHash(EquipId hash) const
{
	const auto light = lights.find(hash);
	if (light == lights.end())
	{
		return cpp::fail(Error::NicknameNotFound);
	}

	return light->second;
}
