#pragma once

#include <FLHook.hpp>

namespace Plugins::SystemSensor
{
	using NetworkId = uint;
	enum class Mode
	{
		Off = 0x00,
		JumpGate = 0x01,
		TradeLane = 0x02,
		Both = 0x1 | 0x2
	};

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

	//! Map of equipment and systems that have sensor networks
	struct ActiveNetwork
	{
		std::list<CARGO_INFO> lastScanList;
		NetworkId availableNetworkId = 0;
		NetworkId lastScanNetworkId = 0;
		bool inJumpGate = false;
		Mode mode = Mode::Off;
	};

	struct SensorSetting final : Reflectable
	{
		std::string system = "fp7_system";
		std::string equipment = "ge_s_scanner_01";
		uint network = 1;
	};

	struct Config final : Reflectable
	{
		std::string File() override { return "config/system_sensor.json"; }

		std::vector<SensorSetting> sensors = {SensorSetting()};
	};

	struct Global
	{
		ReturnCode returnCode = ReturnCode::Default;
		std::map<ClientId, ActiveNetwork> networks;
		std::multimap<EquipId, Sensor> sensorEquip;
		std::multimap<SystemId, Sensor> sensorSystem;
	};
} // namespace Plugins::SystemSensor
