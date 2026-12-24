/**
 * @date Feb, 2010
 * @author Cannon, ported by Raikkonen
 * @defgroup SystemSensor System Sensor
 * @brief
 * The plugin allows players with proper equipment to see player traffic coming through
 * Trade Lanes and Jump Gates in the system, as well as being able to look up
 * their equipment and cargo at the time of using them.
 *
 * @paragraph cmds Player Commands
 * -net <all/jumponly/off> - if player has proper equipment, toggles his scanner between showing JG/TL transits,
 *   JG transits only, and disabling the feature
 * -showscan <name> - shows equipment and cargo carried by the specified player
 * -showscan$ <playerID> - same as above, but with the ID of the player, for names that are difficult to type
 *
 * @paragraph adminCmds Admin Commands
 * None
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "sensors": [
 *         {"systemId": "Li01",
 *          "equipId": "li_gun01_mark01",
 *          "networkId": 1}
 *          ]
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * This plugin does not expose any functionality.
 */

#include "SystemSensor.h"

namespace Plugins::SystemSensor
{
	const auto global = std::make_unique<Global>();
	void LoadSettings()
	{
		auto config = Serializer::JsonToObject<Config>();
		std::ranges::for_each(config.sensors, [](const ReflectableSensor& sensor) {
			Sensor s = {sensor.systemId, sensor.equipId, sensor.networkId};
			global->sensorEquip.insert(std::multimap<EquipId, Sensor>::value_type(CreateID(sensor.equipId.c_str()), s));
			global->sensorSystem.insert(std::multimap<SystemId, Sensor>::value_type(CreateID(sensor.systemId.c_str()), s));
		});
	}

	enum class Traffic
	{
		All,
		JumpOnly,
		Off,
	};

	void UserCmd_Net(ClientId client, Traffic traffic)
	{
		auto& network = global->networks[client];
		if (!network.availableNetworkId)
		{
			PrintUserCmdText(client, L"ERR Sensor network monitoring is not available");
			network.mode = Mode::Off;
			return;
		}

		switch (traffic)
		{
			case Traffic::All:
				PrintUserCmdText(client, L"OK Sensor network monitoring all traffic");
				network.mode = Mode::Both;
				break;
			case Traffic::JumpOnly:
				PrintUserCmdText(client, L"OK Sensor network monitoring jumpgate traffic only");
				network.mode = Mode::JumpGate;
				break;
			case Traffic::Off:
				PrintUserCmdText(client, L"OK Sensor network monitoring disabled");
				network.mode = Mode::Off;
				break;
		}
	}

	void UserCmd_ShowScan(ClientId client, const OnlinePlayer& player)
	{
		const uint networkId = global->networks[client].availableNetworkId;
		const auto target = global->networks.find(player.client);
		if (!networkId || target == global->networks.end() || target->second.lastScanNetworkId != networkId)
		{
			PrintUserCmdText(client, L"ERR Scan data not available");
			return;
		}

		std::wstring eqList;
		for (auto const& ci : target->second.lastScanList)
		{
			std::string hardpoint = ci.hardpoint.value;
			if (!hardpoint.empty())
			{
				Archetype::Equipment* eq = Archetype::GetEquipment(ci.iArchId);
				if (eq && eq->iIdsName)
				{
					std::wstring result;
					switch (Hk::Client::GetEqType(eq))
					{
						case ET_GUN:
						case ET_MISSILE:
						case ET_CD:
						case ET_CM:
						case ET_TORPEDO:
						case ET_OTHER:
							if (!eqList.empty())
								eqList += L",";
							result = Hk::Message::GetWStringFromIdS(eq->iIdsName);
							eqList += result;
							break;
						default:
							break;
					}
				}
			}
		}
		PrintUserCmdText(client, eqList);
		PrintUserCmdText(client, L"OK");
	}

	void UserCmd_ShowScanID(ClientId client, const OnlinePlayerById& player)
	{
		UserCmd_ShowScan(client, player);
	}

	void ClearClientInfo(ClientId& client)
	{
		global->networks.erase(client);
	}

	static void EnableSensorAccess(ClientId client)
	{
		// Retrieve the location and cargo list.
		int holdSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, holdSize);
		const auto systemId = Hk::Player::GetSystem(client);
		if (cargo.has_error() || systemId.has_error())
			return;

		// If this is ship has the right equipment and is in the right system then
		// enable access.
		uint availableNetworkId = 0;
		for (auto& ci : cargo.value())
		{
			if (ci.bMounted)
			{
				auto start = global->sensorEquip.lower_bound(ci.iArchId);
				auto end = global->sensorEquip.upper_bound(ci.iArchId);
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
				PrintUserCmdText(client,
				    L"Connection to tradelane sensor network "
				    L"established. Type /net access network.");
			else
				PrintUserCmdText(client, L"Connection to tradelane sensor network lost.");
		}
	}

	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		EnableSensorAccess(client);
	}

	static void DumpSensorAccess(ClientId client, const std::wstring& type, Mode mode)
	{
		int holdSize = 0;
		const auto cargo = Hk::Player::EnumCargo(client, holdSize);
		const auto location = Hk::Solar::GetLocation(client, IdType::Client);
		const auto playerSystem = Hk::Player::GetSystem(client);
		if (cargo.has_error() || location.has_error() || playerSystem.has_error())
			return;
		const uint systemId = playerSystem.value();

		// Find the sensor network for this system.
		auto siter = global->sensorSystem.lower_bound(systemId);
		if (auto send = global->sensorSystem.upper_bound(systemId); siter == send)
			return;

		// Record the ship's cargo.
		global->networks[client].lastScanList = cargo.value();
		global->networks[client].lastScanNetworkId = siter->second.networkId;

		// Notify any players connected to the the sensor network that this ship is
		// in
		for (const auto& [playerId, sensor] : global->networks)
		{
			if (sensor.availableNetworkId == siter->second.networkId)
			{
				const Universe::ISystem* system = Universe::get_system(systemId);
				if (system && magic_enum::enum_integer(sensor.mode & mode))
				{
					std::wstring sysName = Hk::Message::GetWStringFromIdS(system->strid_name);
					const std::wstring curLocation = Hk::Math::VectorToSectorCoord(systemId, location.value().first);
					PrintUserCmdText(
					    playerId, std::format(L"{}[${}] {} at {} {}", Hk::Client::GetCharacterNameByID(client).value(), client, type, sysName, curLocation));
				}
			}
		}
	}

	// Record jump type.
	int Dock_Call(unsigned int const& ship, unsigned int const& dockTarget, const int& cancel, const enum DOCK_HOST_RESPONSE& response)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value() && (response == PROCEED_DOCK || response == DOCK) && cancel >= 0)
		{
			auto spaceObjType = Hk::Solar::GetType(dockTarget);
			if (spaceObjType.has_error())
			{
				Console::ConWarn(wstos(Hk::Err::ErrGetText(spaceObjType.error())));
				return 0;
			}

			global->networks[client.value()].inJumpGate = spaceObjType.value() == OBJ_JUMP_GATE;
		}

		return 0;
	}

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
			DumpSensorAccess(client, L"exited jumpgate", Mode::JumpGate);
		}
	}

	void GoTradelane(ClientId& client, [[maybe_unused]] struct XGoTradelane const& xgt)
	{
		DumpSensorAccess(client, L"entered tradelane", Mode::TradeLane);
	}

	void StopTradelane(ClientId& client, [[maybe_unused]] const uint& p1, [[maybe_unused]] const uint& p2, [[maybe_unused]] const uint& p3)
	{
		DumpSensorAccess(client, L"exited tradelane", Mode::TradeLane);
	}
	// Client command processing
	const std::vector commands = {
	    PlayerCommand(L"/showscan", L"<charname>", UserCmd_ShowScan, L"Shows equipment and cargo carried by the specified player."),
	    PlayerCommand(L"/showscan$", L"<playerID>", UserCmd_ShowScanID, L"Same as /showscan, but with the ID of the player. Use /ids to see it."),
	    PlayerCommand(L"/net", L"<all/jumponly/off>", UserCmd_Net, L"Toggles your scanner between off, jump gates only, and both tradelanes and jump gates"),
	};
} // namespace Plugins::SystemSensor

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// FLHOOK STUFF
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

using namespace Plugins::SystemSensor;

REFL_AUTO(type(ReflectableSensor), field(equipId, AttrPick(GameList::Equipment), AttrHelp("The equipment that players need for this sensor.")),
    field(systemId, AttrPick(GameList::Systems), AttrHelp("The system that it works in.")),
    field(networkId, AttrHelp("Sensors with the same number work together.")));
REFL_AUTO(type(Config),
    field(sensors, AttrNotEmpty<std::vector<ReflectableSensor>> {}, AttrHelp("The sensors that show players who uses jump gates and trade lanes.")));

DefaultDllMainSettings(LoadSettings);

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("System Sensor");
	pi->shortName("system_sensor");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__DockCall, &Dock_Call);
	pi->emplaceHook(HookedCall::IServerImpl__GoTradelane, &GoTradelane);
	pi->emplaceHook(HookedCall::IServerImpl__StopTradelane, &StopTradelane);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__JumpInComplete, &JumpInComplete);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
