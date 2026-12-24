#include "SystemSensor.h"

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
	void UserCmd_Net(ClientId client, Traffic traffic)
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
	void UserCmd_ShowScan(ClientId client, const OnlinePlayer& player)
	{
		const uint networkId = global->networks[client].availableNetworkId;
		const auto target = global->networks.find(player.client);
		if (!networkId || target == global->networks.end() || target->second.lastScanNetworkId != networkId)
		{
			PrintUserCmdText(client, std::format(L"There is no scan of {}.", player.name));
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
								eqList += L", ";
							result = Hk::Message::GetWStringFromIdS(eq->iIdsName);
							eqList += result;
							break;
						default:
							break;
					}
				}
			}
		}
		PrintUserCmdText(client, eqList.empty() ? L"The scan shows no weapons and no cargo." : eqList);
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

		auto siter = global->sensorSystem.lower_bound(systemId);
		if (auto send = global->sensorSystem.upper_bound(systemId); siter == send)
			return;

		global->networks[client].lastScanList = cargo.value();
		global->networks[client].lastScanNetworkId = siter->second.networkId;

		for (const auto& [playerId, sensor] : global->networks)
		{
			if (sensor.availableNetworkId == siter->second.networkId)
			{
				const Universe::ISystem* system = Universe::get_system(systemId);
				if (system && magic_enum::enum_integer(sensor.mode & mode))
				{
					std::wstring sysName = Hk::Message::GetWStringFromIdS(system->strid_name);
					const std::wstring curLocation = Hk::Math::VectorToSectorCoord(systemId, location.value().first);
					PrintUserCmdText(playerId,
					    std::format(L"{} ({}) {} in {}, sector {}", Hk::Client::GetCharacterNameByID(client).value(), client, type, sysName, curLocation));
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
	 * @param xgt The trade lane.
	 */
	void GoTradelane(ClientId& client, [[maybe_unused]] struct XGoTradelane const& xgt)
	{
		DumpSensorAccess(client, L"has entered a trade lane", Mode::TradeLane);
	}

	/**
	 * @brief Called when a player leaves a trade lane.
	 * @param client The player.
	 */
	void StopTradelane(ClientId& client, [[maybe_unused]] const uint& p1, [[maybe_unused]] const uint& p2, [[maybe_unused]] const uint& p3)
	{
		DumpSensorAccess(client, L"has left a trade lane", Mode::TradeLane);
	}
	const std::vector commands = {
	    PlayerCommand(L"/showscan", L"<player>", UserCmd_ShowScan, L"Shows the weapons and the cargo that a player had when the sensors saw them."),
	    PlayerCommand(L"/net", L"<all/jumponly/off>", UserCmd_Net,
	        L"Shows who uses trade lanes and jump gates, or only jump gates. Your ship needs a sensor for the system."),
	};
} // namespace Plugins::SystemSensor

using namespace Plugins::SystemSensor;

REFL_AUTO(type(SensorSetting), field(system, AttrPick(GameList::Systems), AttrHelp("The system that it works in.")),
    field(equipment, AttrPick(GameList::Equipment), AttrHelp("What players need to have mounted to use it.")),
    field(network, AttrHelp("Sensors with the same number work together: players in one of the systems also see what happens in the others.")));
REFL_AUTO(type(Config), field(sensors, AttrHelp("The sensors that show players who uses jump gates and trade lanes.")));

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name("System Sensor");
	pi->shortName("system_sensor");
	pi->description("Players with some equipment see who uses the trade lanes and jump gates of the system, and can look up what ship and cargo they had.");
	pi->settings<Config>();
	pi->commands(&commands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__DockCall, &Dock_Call);
	pi->emplaceHook(HookedCall::IServerImpl__GoTradelane, &GoTradelane);
	pi->emplaceHook(HookedCall::IServerImpl__StopTradelane, &StopTradelane);
	pi->emplaceHook(HookedCall::IServerImpl__PlayerLaunch, &PlayerLaunch);
	pi->emplaceHook(HookedCall::IServerImpl__JumpInComplete, &JumpInComplete);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
}
