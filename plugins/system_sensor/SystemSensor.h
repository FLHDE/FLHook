#pragma once

#include <FLHook.hpp>

namespace Plugins::SystemSensor
{
	using NetworkId = uint;

	/** @brief What the sensors tell a player about. */
	enum class Mode
	{
		Off = 0x00,
		JumpGate = 0x01,
		TradeLane = 0x02,
		Both = 0x1 | 0x2
	};

	/** @brief A system with sensors, and the equipment that is needed for them. */
	struct Sensor final
	{
		Sensor() = delete;
		Sensor(const std::string& systemId, const std::string& equipId, const NetworkId networkId)
		    : systemId(CreateID(systemId.c_str())), equipId(CreateID(equipId.c_str())), networkId(networkId)
		{
		}

		const SystemId systemId;
		const EquipId equipId;
		const NetworkId networkId;
	};

	/** @brief What a player gets from the sensors, and what the sensors have seen of them. */
	struct ActiveNetwork
	{
		std::list<CARGO_INFO> lastScanList;
		NetworkId availableNetworkId = 0;
		NetworkId lastScanNetworkId = 0;
		bool inJumpGate = false;
		Mode mode = Mode::Off;
	};

	/** @brief Sensors in a system, as they are in the settings. */
	struct SensorSetting final : Reflectable
	{
		std::string system = "fp7_system";
		SETTING(system, "The system that it works in.", Pick(GameList::Systems));

		std::string equipment = "ge_s_scanner_01";
		SETTING(equipment, "What players need to have mounted to use it.", Pick(GameList::Equipment));

		uint network = 1;
		SETTING(network, "Sensors with the same number work together: players in one of the systems also see what happens in the others.");
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/system_sensor.json"; }

		std::vector<SensorSetting> sensors = {SensorSetting()};
		SETTING(sensors, "The sensors that show players who uses jump gates and trade lanes.");
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::map<ClientId, ActiveNetwork> networks;
		std::multimap<EquipId, Sensor> sensorEquip;
		std::multimap<SystemId, Sensor> sensorSystem;
	};
} // namespace Plugins::SystemSensor
