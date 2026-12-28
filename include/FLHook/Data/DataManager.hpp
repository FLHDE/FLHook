#pragma once

#include <FLHook/Export.hpp>
#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Singleton.hpp>

#include <map>
#include <string>

/** @brief A light that ships and solars can have. */
struct Light
{
	std::string nickname;
	uint archId = 0;
	float bulbSize = 0;
	float glowSize = 0;
	float intensity = 0;
	Vector glowColor {};
	Vector color {};
	Vector minColor {};
	bool dockingLight = false;
	bool alwaysOn = false;
	float flareConeMin = 0;
	float flareConeMax = 0;
	int lightSourceCone = 0;

	bool blinks = false;
	float delay = 0;
	float blinkDuration = 0;
};

/** @brief What FLHook reads from the files of the game. */
class DLL DataManager : public Singleton<DataManager>
{
  private:
	std::string dataPath;
	std::map<EquipId, Light> lights;

  public:
	/** @brief Finds out where the data of the game is. */
	DataManager()
	{
		INI_Reader ini;
		ini.open("freelancer.ini", false);
		ini.find_header("Freelancer");
		while (ini.read_value())
		{
			if (ini.is_value("data path"))
			{
				dataPath = ini.get_value_string();
				break;
			}
		}
		ini.close();
	};
	DataManager(const DataManager&) = delete;
	DataManager& operator=(const DataManager&) = delete;

	/**
	 * @brief Finds a file of the game.
	 * @param file The file in the DATA folder, for example "MISSIONS\\empathy.ini".
	 * @return The path of the file.
	 */
	std::string GetPath(const std::string& file) const { return dataPath + "\\" + file; }

#ifdef FLHOOK
	/** @brief Reads all lights of the game. */
	void LoadLights();
#endif

	/**
	 * @brief All lights of the game.
	 * @return The lights with their IDs.
	 */
	const std::map<EquipId, Light>& GetLights() const;

	/**
	 * @brief Finds a light.
	 * @param hash The ID of the light.
	 * @return The light, or an error.
	 */
	cpp::result<const Light&, Error> FindLightByHash(EquipId hash) const;
};
