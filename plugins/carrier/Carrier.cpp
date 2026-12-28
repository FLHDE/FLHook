// After the carriers of Freelancer: Sirius Revival by Skotty.

#include "Carrier.hpp"

#include <queue>

namespace Plugins::Carrier
{
	const auto global = std::make_unique<Global>();

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Ships and passengers
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Checks whether the ship of a player can take others on board.
	 * @param client The player.
	 * @return The settings of the ship, or null if it can't.
	 */
	static const CarrierShip* FindCarrierShip(ClientId client)
	{
		const auto& ships = global->config.ships;
		const auto ship =
		    std::ranges::find_if(ships, [client](const CarrierShip& item) { return CreateID(item.ship.c_str()) == Players[client].shipArchetype; });
		return ship == ships.end() ? nullptr : &*ship;
	}

	/**
	 * @brief Finds what is known about a player who has docked at a ship.
	 * @param client The player.
	 * @return The passenger, or null if the player is none.
	 */
	static Passenger* FindPassenger(ClientId client)
	{
		auto& passengers = global->list.passengers;
		const auto name = Hk::Client::GetCharacterNameByID(client);
		const auto passenger = name.has_value() ? std::ranges::find(passengers, name.value(), &Passenger::name) : passengers.end();
		return passenger == passengers.end() ? nullptr : &*passenger;
	}

	/** @brief Stores who is on board of which ship. */
	static void Save()
	{
		Serializer::SaveToJson(global->list);
	}

	/**
	 * @brief Forgets a passenger.
	 * @param name The name of the player.
	 */
	static void RemovePassenger(const std::wstring& name)
	{
		if (std::erase_if(global->list.passengers, [&name](const Passenger& passenger) { return passenger.name == name; }))
			Save();
	}

	/**
	 * @brief Counts who is on board of a ship. Those who are not online need no room.
	 * @param carrier The player with the ship.
	 * @return The number of players.
	 */
	static size_t CountPassengers(const std::wstring& carrier)
	{
		return std::ranges::count_if(global->list.passengers, [&carrier](const Passenger& passenger) {
			return passenger.carrier == carrier && passenger.place != Place::Outside && Hk::Client::GetClientIdFromCharName(passenger.name).has_value();
		});
	}

	/**
	 * @brief Checks whether two players are in the same group.
	 * @param client The first player.
	 * @param other The second player.
	 * @return True if that is the case.
	 */
	static bool AreInSameGroup(ClientId client, ClientId other)
	{
		const auto members = Hk::Player::GetGroupMembers(client);
		return members.has_value() && std::ranges::find(members.value(), other, &GroupMember::client) != members.value().end();
	}

	/**
	 * @brief Finds the place where others dock at a ship.
	 * @param ship The ship.
	 * @param settings The settings of the ship.
	 * @return The place and the rotation of the ship.
	 */
	static std::pair<Vector, Matrix> GetDock(uint ship, const CarrierShip& settings)
	{
		auto [position, rotation] = Hk::Solar::GetLocation(ship, IdType::Ship).value_or(std::pair<Vector, Matrix> {});
		const auto& [x, y, z] = settings.dockPosition;
		position.x += rotation.data[0][0] * x + rotation.data[0][1] * y + rotation.data[0][2] * z;
		position.y += rotation.data[1][0] * x + rotation.data[1][1] * y + rotation.data[1][2] * z;
		position.z += rotation.data[2][0] * x + rotation.data[2][1] * y + rotation.data[2][2] * z;
		return {position, rotation};
	}

	/**
	 * @brief Finds out why nobody can get to a ship or away from it now.
	 * @param client The player with the ship.
	 * @return The reason, or an empty text if they can.
	 */
	static std::wstring FindProblem(ClientId client)
	{
		const auto name = Hk::Client::GetCharacterNameByID(client).value_or(L"");
		if (const auto* ship = FindShip(Players[client].shipId); ship && ship->get_cloak_percentage() > 0)
			return std::format(L"The ship of {} is not completely visible.", name);
		if (ClientInfo[client].isInTradelane)
			return std::format(L"The ship of {} is in a trade lane.", name);
		if (global->isJumping[client])
			return std::format(L"The ship of {} is about to jump.", name);
		return L"";
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// The way to the ship
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds the next jump gate or jump hole on the shortest way to another system.
	 * @param from The system where the way begins.
	 * @param to The other system.
	 * @return The jump gate or jump hole, or 0 if there is no way.
	 */
	static uint FindNextJump(uint from, uint to)
	{
		if (global->jumps.empty())
		{
			for (const auto* object = CObject::FindFirst(CObject::CSOLAR_OBJECT); object; object = CObject::FindNext())
			{
				const auto* solar = static_cast<const CSolar*>(object);
				const auto type = Hk::Solar::GetType(solar->get_id());
				if (type.has_value() && type.value() & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE))
					global->jumps.push_back({solar->get_id(), Hk::Solar::GetSystemBySpaceId(solar->get_id()).value_or(0), solar->get_dest_system()});
			}
		}

		// This goes back from the other system. So the first jump that begins in this one is on the shortest way.
		std::set<uint> known = {to};
		std::queue<uint> systems;
		systems.push(to);
		while (!systems.empty())
		{
			for (const auto& jump : global->jumps)
			{
				if (jump.to != systems.front() || known.contains(jump.from))
					continue;
				if (jump.from == from)
					return jump.object;
				known.insert(jump.from);
				systems.push(jump.from);
			}
			systems.pop();
		}
		return 0;
	}

	/**
	 * @brief Finds the system of a base.
	 * @param base The nickname of the base.
	 * @return The system, or 0 if there is no such base.
	 */
	static uint GetSystemOfBase(const std::string& base)
	{
		const auto* data = Universe::get_base(CreateID(base.c_str()));
		return data ? data->systemId : 0;
	}

	/**
	 * @brief Finds out where a passenger gets to when they undock.
	 * @param passenger The passenger.
	 * @return The ship that they come from, or the best other place if it is not there.
	 */
	static Destination FindDestination(const Passenger& passenger)
	{
		if (const auto carrier = Hk::Client::GetClientIdFromCharName(passenger.carrier); carrier.has_value())
		{
			const auto client = carrier.value();
			const auto* ship = FindCarrierShip(client);
			if (const uint id = Players[client].shipId; ship && id && FindShip(id))
			{
				const auto [position, rotation] = GetDock(id, *ship);
				return {0, Players[client].systemId, position, rotation, FindProblem(client)};
			}
			if (const uint base = Players[client].baseId; base && !FindPassenger(client))
				return {base, 0, {}, {}, L""};
		}

		if (!passenger.base.empty())
			return {CreateID(passenger.base.c_str()), 0, {}, {}, L""};
		return {0, CreateID(passenger.system.c_str()), passenger.position, EulerMatrix(passenger.rotation), L""};
	}

	/**
	 * @brief Brings a passenger who has undocked nearer to the ship that they come from: to the ship, through the next jump gate, or back on board.
	 * @param client The passenger.
	 */
	static void Follow(ClientId client)
	{
		auto* passenger = FindPassenger(client);
		global->isWaiting[client] = false;
		if (!passenger || passenger->place != Place::Leaving)
			return;

		const uint system = Players[client].systemId;
		const auto destination = FindDestination(*passenger);
		if (!destination.problem.empty())
		{
			if (system == GetSystemOfBase(passenger->interior))
			{
				PrintUserCmdText(client, destination.problem + L" You can't leave it now.");
				Hk::Player::Beam(client, CreateID(passenger->interior.c_str()));
			}
			else
				global->isWaiting[client] = true;
			return;
		}

		if (!destination.base && destination.system != system)
		{
			// This function is called again when the ship is in the next system
			const uint jump = FindNextJump(system, destination.system);
			if (jump && Hk::Player::InstantDock(client, jump).has_value())
				return;
			PrintUserCmdText(client, L"There is no way to the ship that you come from.");
		}
		else if (destination.base)
			Hk::Player::Beam(client, destination.base);
		else
		{
			Hk::Player::RelocateClient(client, destination.position, destination.rotation);
			if (const auto carrier = Hk::Client::GetClientIdFromCharName(passenger->carrier); carrier.has_value())
				PrintUserCmdText(carrier.value(), std::format(L"{} has left your ship.", passenger->name));
		}

		// Beam can have removed the passenger
		if (passenger = FindPassenger(client); passenger)
		{
			passenger->place = Place::Outside;
			Save();
		}
	}

	/** @brief Lets passengers go on who had to wait. Those who leave the group don't come back to the ship any more. Is called once per second. */
	void CheckPassengers()
	{
		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
		{
			if (global->isWaiting[client])
				Follow(client);

			// This is only checked in space, because the group can be different while they come back after they have died
			auto* passenger = global->config.onlyGroup && Players[client].shipId ? FindPassenger(client) : nullptr;
			if (!passenger || passenger->place != Place::Outside || passenger->carrier.empty())
				continue;
			if (const auto carrier = Hk::Client::GetClientIdFromCharName(passenger->carrier); carrier.has_value() && !AreInSameGroup(client, carrier.value()))
			{
				PrintUserCmdText(client,
				    std::format(L"You are not in the group of {0} any more, so you don't come back to the ship of {0} when you die.", passenger->carrier));
				passenger->carrier.clear();
				Save();
			}
		}
	}

	const std::vector<Timer> timers = {{CheckPassengers, 1}};

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Hooks
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Called after a player has undocked, or has logged in in space.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void AfterPlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		global->isJumping[client] = false;
		auto* passenger = FindPassenger(client);
		if (!passenger || passenger->place == Place::Outside)
			return;

		if (passenger->place == Place::Leaving)
			Hk::Player::Beam(client, CreateID(passenger->interior.c_str())); // they had left the server before they were at the ship
		else
		{
			passenger->place = Place::Leaving;
			Save();
		}
	}

	/**
	 * @brief Called when a player controls the ship again after undocking.
	 * @param base The object in space from which they come.
	 * @param ship The ship.
	 */
	void AfterLaunchComplete(uint& base, uint& ship)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); base && client.has_value())
			Follow(client.value());
	}

	/**
	 * @brief Called when a ship came to another system.
	 * @param system The system.
	 * @param ship The ship.
	 */
	void AfterJumpInComplete([[maybe_unused]] uint& system, uint& ship)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value())
		{
			global->isJumping[client.value()] = false;
			Follow(client.value());
		}
	}

	/**
	 * @brief Called after a player came to a base, or has logged in on one.
	 * @param base The base.
	 * @param client The player.
	 */
	void AfterBaseEnter(BaseId& base, ClientId& client)
	{
		global->isJumping[client] = false;
		global->isWaiting[client] = false;

		const auto name = Hk::Client::GetCharacterNameByID(client);
		if (name.has_error())
			return;

		if (auto* passenger = FindPassenger(client); passenger && CreateID(passenger->interior.c_str()) == base)
		{
			passenger->place = Place::OnBoard;
			Save();
			return;
		}
		RemovePassenger(name.value());

		bool isCarrier = false;
		for (auto& passenger : global->list.passengers)
		{
			if (passenger.carrier != name.value())
				continue;
			passenger.base = ToNarrow(Hk::Client::GetBaseNickByID(base).value_or(L""));
			isCarrier = true;
		}
		if (isCarrier)
			Save();
	}

	/**
	 * @brief Called when a ship gets an answer because it wants to dock.
	 * @param shipId The ship.
	 * @param target Where it wants to dock.
	 * @param dockPortIndex The place, or -1 if it does not want to dock any more.
	 * @param response The answer.
	 */
	void DockCall(const uint& shipId, const uint& target, const int& dockPortIndex, const DOCK_HOST_RESPONSE& response)
	{
		const auto client = Hk::Client::GetClientIdByShip(shipId);
		if (client.has_error())
			return;
		const auto type = Hk::Solar::GetType(target);
		const bool isJump = type.has_value() && type.value() & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE);
		global->isJumping[client.value()] = isJump && dockPortIndex != -1 && response != ACCESS_DENIED && response != DOCK_DENIED;
	}

	/**
	 * @brief Called when a player wants to create a character. Nothing is known about it, also if there was another one with this name before.
	 * @param info The character.
	 * @param client The player.
	 */
	void CreateNewCharacter(const SCreateCharacterInfo& info, [[maybe_unused]] ClientId& client)
	{
		const std::wstring name = info.wszCharname;
		if (Hk::Client::GetAccountByCharName(name).has_value())
			return; // the server refuses this one

		RemovePassenger(name);
		for (auto& passenger : global->list.passengers)
		{
			if (passenger.carrier == name)
				passenger.carrier.clear();
		}
	}

	/**
	 * @brief Called after a character was renamed.
	 * @param oldAccount The account that it had.
	 * @param oldName The name that it had.
	 * @param newAccount The account that it has now.
	 * @param newName The name that it has now.
	 */
	void MoveCharacter(
	    [[maybe_unused]] CAccount* const& oldAccount, const std::wstring& oldName, [[maybe_unused]] CAccount* const& newAccount, const std::wstring& newName)
	{
		for (auto& passenger : global->list.passengers)
		{
			for (auto* name : {&passenger.name, &passenger.carrier})
			{
				if (*name == oldName)
					*name = newName;
			}
		}
		Save();
	}

	/**
	 * @brief Forgets a player who leaves the server. Who is on board of which ship is still known.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->isJumping[client] = false;
		global->isWaiting[client] = false;
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->list = Serializer::JsonToObject<PassengerList>();
		for (const auto& ship : global->config.ships)
		{
			if (!GetSystemOfBase(ship.interior))
				Console::ConWarn(std::format("Carrier: there is no base with the name {}, so nobody can dock at {}.", ship.interior, ship.ship));
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Commands
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds out why a player can't dock at the ship of another one.
	 * @param client The player.
	 * @param carrier The other player.
	 * @return The reason, or an empty text if they can.
	 */
	static std::wstring FindDockingProblem(ClientId client, ClientId carrier)
	{
		const auto* settings = FindCarrierShip(carrier);
		if (!settings)
			return L"This ship can't take others on board.";

		const auto tooLarge = CreateIDs(global->config.tooLargeShips);
		if (FindCarrierShip(client) || std::ranges::find(tooLarge, Players[client].shipArchetype) != tooLarge.end())
			return L"Your ship is too large to dock there.";
		if (global->config.onlyGroup && !AreInSameGroup(client, carrier))
			return L"You can only dock at ships of your group.";
		if (const auto* ship = FindShip(Players[client].shipId); ship && ship->get_cloak_percentage() > 0)
			return L"You can't dock while your ship is not completely visible.";
		if (auto problem = FindProblem(carrier); !problem.empty())
			return problem;

		const auto position = Hk::Solar::GetLocation(Players[client].shipId, IdType::Ship);
		if (const auto dock = GetDock(Players[carrier].shipId, *settings).first;
		    position.has_error() || Hk::Math::Distance3D(position.value().first, dock) > global->config.dockDistance)
			return std::format(L"You have to be closer than {:.0f} metres to dock.", global->config.dockDistance);
		if (CountPassengers(Hk::Client::GetCharacterNameByID(carrier).value_or(L"")) >= settings->slots)
			return L"There is no room for another ship.";

		// Otherwise they would not get back
		const uint interior = GetSystemOfBase(settings->interior);
		if (const uint system = Players[client].systemId; !interior || (interior != system && !FindNextJump(interior, system)))
			return L"You can't dock at ships in this system.";
		return L"";
	}

	/**
	 * @brief Brings a player on board of a ship.
	 * @param client The player.
	 * @param carrier The player with the ship.
	 */
	static void Dock(ClientId client, ClientId carrier)
	{
		const auto [position, rotation] = Hk::Solar::GetLocation(Players[client].shipId, IdType::Ship).value(); // FindDockingProblem has checked this
		Passenger passenger;
		passenger.name = Hk::Client::GetCharacterNameByID(client).value_or(L"");
		passenger.carrier = Hk::Client::GetCharacterNameByID(carrier).value_or(L"");
		passenger.interior = FindCarrierShip(carrier)->interior;
		passenger.system = ToNarrow(Hk::Client::GetSystemNickByID(Players[client].systemId).value_or(L""));
		passenger.position = position;
		passenger.rotation = Hk::Math::MatrixToEuler(rotation);

		// This has to be known before they are on the base
		RemovePassenger(passenger.name);
		global->list.passengers.push_back(passenger);
		Save();
		if (Hk::Player::Beam(client, CreateID(passenger.interior.c_str())).has_error())
		{
			RemovePassenger(passenger.name);
			PrintUserCmdText(client, L"Docking is not possible now.");
			return;
		}
		PrintUserCmdText(client, std::format(L"You are on board of the ship of {}. Undock to leave it.", passenger.carrier));
		PrintUserCmdText(carrier, std::format(L"{} is on board of your ship.", passenger.name));
	}

	/**
	 * @brief The command /dock: docks at the ship that the player has targeted.
	 * @param client The player.
	 */
	void UserCmdDock(ClientId client)
	{
		if (Hk::Player::GetShip(client).has_error())
		{
			PrintUserCmdText(client, L"You have to be in space to dock.");
			return;
		}

		const auto carrier = Hk::Client::GetClientIdByShip(Hk::Player::GetTarget(client).value_or(0));
		if (carrier.has_error())
		{
			PrintUserCmdText(client, L"Select the ship of a player at which you want to dock.");
			return;
		}

		if (const auto problem = FindDockingProblem(client, carrier.value()); !problem.empty())
		{
			PrintUserCmdText(client, problem);
			pub::Player::SendNNMessage(client, pub::GetNicknameId("cannot_dock"));
			return;
		}
		Dock(client, carrier.value());
	}

	const std::vector commands = {
	    PlayerCommand(L"/dock", L"", UserCmdDock, L"Docks at the ship of another player that is large enough. Select it, and fly close to it first."),
	};
} // namespace Plugins::Carrier

using namespace Plugins::Carrier;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Carrier");
	info->SetShortName("carrier");
	info->SetDescription("Players can dock at the large ships of others. While they are on board, they are on a base that you choose. When they undock, they "
	                     "are where the ship is "
	                     "then, and they come back to it when they die.");
	info->SetSettings<Config>();
	info->SetCommands(&commands);
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(FLHook__ClearClientInfo, &ClearClientInfo, After);
	info->AddHook(FLHook__MoveCharacter, &MoveCharacter, After);
	info->AddHook(IServerImpl__PlayerLaunch, &AfterPlayerLaunch, After);
	info->AddHook(IServerImpl__LaunchComplete, &AfterLaunchComplete, After);
	info->AddHook(IServerImpl__JumpInComplete, &AfterJumpInComplete, After);
	info->AddHook(IServerImpl__BaseEnter, &AfterBaseEnter, After);
	info->AddHook(IServerImpl__CreateNewCharacter, &CreateNewCharacter);
	info->AddHook(IEngine__DockCall, &DockCall, After);
}
