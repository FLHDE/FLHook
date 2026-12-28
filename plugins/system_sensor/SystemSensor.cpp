#include "SystemSensor.hpp"

namespace Plugins::SystemSensor
{
	const auto global = std::make_unique<Global>();

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		global->sensorEquip.clear();
		global->sensorSystem.clear();
		for (const auto& setting : config.sensors)
		{
			const Sensor sensor = {setting.system, setting.equipment, setting.network};
			global->sensorEquip.emplace(CreateID(setting.equipment.c_str()), sensor);
			global->sensorSystem.emplace(CreateID(setting.system.c_str()), sensor);
		}
	}

	/** @brief What the player wants to see. */
	enum class Traffic
	{
		All,
		JumpOnly,
		Off,
	};

	/**
	 * @brief The command /net: chooses what the player gets to know from the sensors.
	 * @param client The player.
	 * @param traffic What the player wants to see.
	 */
	void UserCmdNet(ClientId client, Traffic traffic)
	{
		auto& network = global->networks[client];
		if (!network.availableNetworkId)
		{
			PrintUserCmdText(client, L"Your ship has no sensor for this system.");
			network.mode = Mode::Off;
			return;
		}

		switch (traffic)
		{
			case Traffic::All:
				PrintUserCmdText(client, L"You see all traffic in the network of sensors now.");
				network.mode = Mode::Both;
				break;
			case Traffic::JumpOnly:
				PrintUserCmdText(client, L"You see the traffic at jump gates in the network of sensors now.");
				network.mode = Mode::JumpGate;
				break;
			case Traffic::Off:
				PrintUserCmdText(client, L"You no longer see the traffic in the network of sensors.");
				network.mode = Mode::Off;
				break;
		}
	}

	/**
	 * @brief The command /showscan: shows the equipment of a player that the sensors have seen.
	 * @param client The player.
	 * @param player The other player.
	 */
	void UserCmdShowScan(ClientId client, const OnlinePlayer& player)
	{
		const uint networkId = global->networks[client].availableNetworkId;
		const auto target = global->networks.find(player.client);
		if (!networkId || target == global->networks.end() || target->second.lastScanNetworkId != networkId)
		{
			PrintUserCmdText(client, std::format(L"There is no scan of {}.", player.name));
			return;
		}

		std::wstring items;
		for (auto const& item : target->second.lastScanList)
		{
			std::string hardpoint = item.hardpoint.value;
			if (!hardpoint.empty())
			{
				Archetype::Equipment* equipment = Archetype::GetEquipment(item.archId);
				if (equipment && equipment->iIdsName)
				{
					std::wstring result;
					switch (Hk::Client::GetEqType(equipment))
					{
						case EquipmentType::Gun:
						case EquipmentType::Missile:
						case EquipmentType::CruiseDisruptor:
						case EquipmentType::Countermeasure:
						case EquipmentType::Torpedo:
						case EquipmentType::Other:
							if (!items.empty())
								items += L", ";
							result = Hk::Message::GetWStringFromIdS(equipment->iIdsName);
							items += result;
							break;
						default:
							break;
					}
				}
			}
		}
		PrintUserCmdText(client, items.empty() ? L"The scan shows no weapons and no cargo." : items);
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->networks.erase(client);
	}

	/**
	 * @brief Finds out which network of sensors a player can use with their ship in this system.
	 * @param client The player.
	 */
	static void EnableSensorAccess(ClientId client)
	{
		int holdSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, holdSize);
		const auto systemId = Hk::Player::GetSystem(client);
		if (cargo.has_error() || systemId.has_error())
			return;

		uint availableNetworkId = 0;
		for (auto& item : cargo.value())
		{
			if (item.isMounted)
			{
				auto start = global->sensorEquip.lower_bound(item.archId);
				auto end = global->sensorEquip.upper_bound(item.archId);
				while (start != end)
				{
					if (start->second.systemId == systemId.value())
					{
						availableNetworkId = start->second.networkId;
						break;
					}
					++start;
				}
			}
		}

		if (availableNetworkId != global->networks[client].availableNetworkId)
		{
			global->networks[client].availableNetworkId = availableNetworkId;
			if (availableNetworkId)
				PrintUserCmdText(client, L"Your ship can use the sensors in this system. Type /net all to see who uses trade lanes and jump gates.");
			else
				PrintUserCmdText(client, L"Your ship can no longer use the sensors.");
		}
	}

	/**
	 * @brief Called when a player has undocked.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		EnableSensorAccess(client);
	}

	/**
	 * @brief Tells everyone in the network that the sensors have seen a player, and remembers their equipment.
	 * @param client The player.
	 * @param type What the player has done, for the message.
	 * @param mode Which sensors have seen it.
	 */
	static void DumpSensorAccess(ClientId client, const std::wstring& type, Mode mode)
	{
		int holdSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, holdSize);
		const auto location = Hk::Solar::GetLocation(client, IdType::Client);
		const auto playerSystem = Hk::Player::GetSystem(client);
		if (cargo.has_error() || location.has_error() || playerSystem.has_error())
			return;
		const uint systemId = playerSystem.value();

		auto systemSensor = global->sensorSystem.lower_bound(systemId);
		if (auto send = global->sensorSystem.upper_bound(systemId); systemSensor == send)
			return;

		global->networks[client].lastScanList = cargo.value();
		global->networks[client].lastScanNetworkId = systemSensor->second.networkId;

		for (const auto& [playerId, sensor] : global->networks)
		{
			if (sensor.availableNetworkId == systemSensor->second.networkId)
			{
				const Universe::ISystem* system = Universe::get_system(systemId);
				if (system && magic_enum::enum_integer(sensor.mode & mode))
				{
					std::wstring systemName = Hk::Message::GetWStringFromIdS(system->strid_name);
					const std::wstring sector = Hk::Math::VectorToSectorCoord(systemId, location.value().first);
					PrintUserCmdText(playerId,
					    std::format(L"{} ({}) {} in {}, sector {}", Hk::Client::GetCharacterNameByID(client).value_or(L""), client, type, systemName, sector));
				}
			}
		}
	}

	/**
	 * @brief Called when a ship gets permission to dock. Remembers whether it is at a jump gate.
	 * @param ship The ship.
	 * @param dockTarget What the ship docks at.
	 * @param cancel The docking point, or -1 if the ship can't dock.
	 * @param response What the base answers.
	 * @return Always 0, which lets the server go on.
	 */
	int DockCall(unsigned int const& ship, unsigned int const& dockTarget, const int& cancel, const enum DOCK_HOST_RESPONSE& response)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value() && (response == PROCEED_DOCK || response == DOCK) && cancel >= 0)
		{
			auto objectType = Hk::Solar::GetType(dockTarget);
			if (objectType.has_error())
			{
				Console::ConWarn(ToNarrow(Hk::Err::ErrGetText(objectType.error())));
				return 0;
			}

			global->networks[client.value()].inJumpGate = objectType.value() == OBJ_JUMP_GATE;
		}

		return 0;
	}

	/**
	 * @brief Called when a player has arrived in another system.
	 * @param system The system.
	 * @param ship The ship.
	 */
	void JumpInComplete([[maybe_unused]] SystemId& system, [[maybe_unused]] ShipId& ship)
	{
		const auto found = Hk::Client::GetClientIdByShip(ship);
		if (found.has_error())
			return;

		const ClientId client = found.value();
		EnableSensorAccess(client);
		if (global->networks[client].inJumpGate)
		{
			global->networks[client].inJumpGate = false;
			DumpSensorAccess(client, L"has come out of a jump gate", Mode::JumpGate);
		}
	}

	/**
	 * @brief Called when a player enters a trade lane.
	 * @param client The player.
	 * @param tradelane The trade lane.
	 */
	void GoTradelane(ClientId& client, [[maybe_unused]] struct XGoTradelane const& tradelane)
	{
		DumpSensorAccess(client, L"has entered a trade lane", Mode::TradeLane);
	}

	/**
	 * @brief Called when a player leaves a trade lane.
	 * @param client The player.
	 * @param shipId The ship.
	 * @param tradelaneRing1 One of the rings.
	 * @param tradelaneRing2 The other ring.
	 */
	void StopTradelane(
	    ClientId& client, [[maybe_unused]] const uint& shipId, [[maybe_unused]] const uint& tradelaneRing1, [[maybe_unused]] const uint& tradelaneRing2)
	{
		DumpSensorAccess(client, L"has left a trade lane", Mode::TradeLane);
	}
	const std::vector commands = {
	    PlayerCommand(L"/showscan", L"<player>", UserCmdShowScan, L"Shows the weapons and the cargo that a player had when the sensors saw them."),
	    PlayerCommand(L"/net", L"<all/jumponly/off>", UserCmdNet,
	        L"Shows who uses trade lanes and jump gates, or only jump gates. Your ship needs a sensor for the system."),
	};
} // namespace Plugins::SystemSensor

using namespace Plugins::SystemSensor;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("System Sensor");
	info->SetShortName("system_sensor");
	info->SetDescription(
	    "Players with some equipment see who uses the trade lanes and jump gates of the system, and can look up what ship and cargo they had.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetReturnCode(&global->returnCode);
	info->AddHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	info->AddHook(HookedCall::IEngine__DockCall, &DockCall);
	info->AddHook(HookedCall::IServerImpl__GoTradelane, &GoTradelane);
	info->AddHook(HookedCall::IServerImpl__StopTradelane, &StopTradelane);
	info->AddHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	info->AddHook(HookedCall::IServerImpl__JumpInComplete, &JumpInComplete);
	info->AddHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
