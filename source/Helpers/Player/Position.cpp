#include "Helpers/Player/CharacterEditor.hpp"
#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Finds the base at which a player is docked. */
	cpp::result<const BaseId, Error> GetCurrentBase(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint base = 0;
		pub::Player::GetBase(client, base);
		if (base)
		{
			return base;
		}

		return cpp::fail(Error::PlayerNotDocked);
	}

	/** @brief Finds the system of a player. */
	cpp::result<const SystemId, Error> GetSystem(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint system = 0;
		pub::Player::GetSystem(client, system);
		if (!system)
			return cpp::fail(Error::InvalidSystem);

		return system;
	}

	/** @brief Finds in which system a player is. */
	std::string GetPlayerSystemS(ClientId client)
	{
		uint systemId = 0;
		pub::Player::GetSystem(client, systemId);
		char systemName[1024] = "";
		pub::GetSystemNickname(systemName, sizeof(systemName), systemId);
		return systemName;
	}

	/** @brief Finds a system. */
	cpp::result<const uint, Error> GetSystemByNickname(std::variant<std::string, std::wstring> nickname)
	{
		uint system = 0;
		const std::string name = std::holds_alternative<std::string>(nickname) ? std::get<std::string>(nickname) : ToNarrow(std::get<std::wstring>(nickname));
		pub::GetSystemID(system, name.c_str());
		if (!system)
			return cpp::fail(Error::InvalidSystem);

		return system;
	}

	/** @brief Checks whether anyone is near a player who does not belong to their group. */
	bool IsInRange(ClientId client, float distance)
	{
		const auto members = GetGroupMembers(ToWChar(Players.GetActiveCharacterName(client)));
		if (members.has_error())
		{
			return false;
		}

		uint ship = 0;
		pub::Player::GetShip(client, ship);

		Vector position {};
		Matrix orientation {};
		pub::SpaceObj::GetLocation(ship, position, orientation);

		uint systemId = 0;
		pub::Player::GetSystem(client, systemId);

		for (const ClientId client2 : Client::GetClientsInSystem(systemId))
		{
			uint ship2 = 0;
			pub::Player::GetShip(client2, ship2);

			Vector position2 {};
			Matrix orientation2 {};
			pub::SpaceObj::GetLocation(ship2, position2, orientation2);

			// The others in the group don't count
			if (std::ranges::find(members.value(), client2, &GroupMember::client) != members.value().end())
				continue;

			if (Hk::Math::Distance3D(position, position2) < distance)
				return true;
		}
		return false;
	}

	static std::set<uint> landingPlayers; // their ships are still in space

	/** @brief Called with each update. Forgets the players whose ships are gone by now. */
	void CheckLandings()
	{
		std::erase_if(landingPlayers, [](ClientId client) { return Hk::Player::GetShip(client).has_error(); });
	}

	/** @brief Moves a player to a base. */
	cpp::result<void, Error> Beam(const PlayerRef& player, const IdOrName& targetBase)
	{
		uint baseId = 0;
		if (std::holds_alternative<std::wstring>(targetBase))
		{
			const std::string baseName = ToNarrow(std::get<std::wstring>(targetBase));

			if (pub::GetBaseID(baseId, baseName.c_str()) == -4)
			{
				return cpp::fail(Error::InvalidBaseName);
			}
		}
		else
		{
			baseId = std::get<uint>(targetBase);
		}

		const auto& forbidden = FLHookConfig::GetConst()->general.noBeamBasesHashed;
		if (std::ranges::find(forbidden, baseId) != forbidden.end())
		{
			return cpp::fail(Error::InvalidBaseName);
		}

		const Universe::IBase* base = Universe::get_base(baseId);
		const auto nickname = Client::GetBaseNickByID(baseId);
		if (!base || nickname.has_error())
		{
			return cpp::fail(Error::InvalidBase);
		}

		ClientId client = Hk::Client::ExtractClientID(player);
		if (client == UINT_MAX)
			return CharacterEditor::Change(player, [&nickname](CharacterDetails& details) { details.base = ToNarrow(nickname.value()); });

		if (const auto ship = Hk::Player::GetShip(client); ship.has_error())
		{
			return cpp::fail(ship.error());
		}

		// The game takes the ship out of space a moment later. Another landing before that would put them on the first base, but in the system of the second.
		if (landingPlayers.contains(client))
		{
			return cpp::fail(Error::PlayerNotInSpace);
		}

		uint systemId = 0;
		pub::Player::GetSystem(client, systemId);
		pub::Player::ForceLand(client, baseId);
		landingPlayers.insert(client);

		// In another system, the player has to select the character again
		if (base->systemId != systemId)
		{
			Server.BaseEnter(baseId, client);
			Server.BaseExit(baseId, client);
			auto fileName = Client::GetCharFileName(client);
			if (fileName.has_error())
			{
				return cpp::fail(fileName.error());
			}
			const std::wstring newFile = fileName.value() + L".fl";
			CHARACTER_ID characterId;
			strcpy_s(characterId.szCharFilename, ToNarrow(newFile.substr(0, 14)).c_str());
			Server.CharacterSelect(characterId, client);
		}

		return {};
	}

	/** @brief Moves a ship to another place in the same system. */
	void RelocateClient(ClientId client, Vector destination, const Matrix& orientation)
	{
		Quaternion rotation = Math::MatrixToQuaternion(orientation);

		FLPACKET_LAUNCH launch {};
		launch.ship = ClientInfo[client].ship;
		launch.iBase = 0;
		launch.iState = 0xFFFFFFFF;
		launch.fRotate[0] = rotation.w;
		launch.fRotate[1] = rotation.x;
		launch.fRotate[2] = rotation.y;
		launch.fRotate[3] = rotation.z;
		launch.fPos[0] = destination.x;
		launch.fPos[1] = destination.y;
		launch.fPos[2] = destination.z;

		hookClient->Send_FLPACKET_SERVER_LAUNCH(client, launch);

		uint systemId = 0;
		pub::Player::GetSystem(client, systemId);
		pub::SpaceObj::Relocate(ClientInfo[client].ship, systemId, destination, orientation);
	}

	/** @brief Docks a ship at once. */
	cpp::result<void, Error> InstantDock(ClientId client, uint dockObject)
	{
		RETURN_IF_OFFLINE(client);

		uint ship = 0;
		pub::Player::GetShip(client, ship);
		if (!ship)
			return cpp::fail(Error::PlayerNotInSpace);

		uint systemId = 0;
		uint otherSystemId = 0;
		pub::SpaceObj::GetSystem(ship, systemId);
		pub::SpaceObj::GetSystem(dockObject, otherSystemId);
		if (systemId != otherSystemId)
		{
			return cpp::fail(Error::PlayerNotInSpace);
		}

		int dockPortIndex = 0;
		DOCK_HOST_RESPONSE response = PROCEED_DOCK;
		if (CallPluginsBefore(HookedCall::IEngine__DockCall, std::as_const(ship), std::as_const(dockObject), dockPortIndex, response))
			return cpp::fail(Error::DockingDenied);

		try
		{
			pub::SpaceObj::InstantDock(ship, dockObject, 1);
		}
		catch (...)
		{
			return cpp::fail(Error::PlayerNotInSpace);
		}

		return {};
	}

	static std::vector<Waypoint>* wantedPath = nullptr; // while FindBestPath waits for it

	/**
	 * @brief Asks the game for the best path. It answers before this returns.
	 * @param client The player who gets it.
	 * @param start Where it starts.
	 * @param target Where it ends.
	 */
	static void RequestBestPath(ClientId client, const Waypoint& start, const Waypoint& target)
	{
		BestPathInfo request {.reputation = Players[client].iReputation, .waypoints = {start, target}};
		Server.RequestBestPath(client, reinterpret_cast<uchar*>(&request), sizeof(request));
	}

	/** @brief Called when the game has found a best path. */
	bool KeepBestPath(const BestPathInfo& path)
	{
		if (!wantedPath)
			return false;
		if (!path.isImpossible)
			wantedPath->assign(path.waypoints, path.waypoints + path.count);
		return true;
	}

	/**
	 * @brief Finds the best path between two places, like the game does it for the map: through trade lanes, and through jump gates if they are in different
	 * systems.
	 */
	cpp::result<std::vector<Waypoint>, Error> FindBestPath(const PlayerRef& player, const Waypoint& start, const Waypoint& target)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		std::vector<Waypoint> path;
		wantedPath = &path;
		TRY_HOOK
		{
			RequestBestPath(client, start, target);
		}
		CATCH_HOOK({})
		wantedPath = nullptr;
		return path;
	}

	/** @brief Sets the waypoints of a player to the best path between two places. */
	cpp::result<int, Error> SendBestPath(const PlayerRef& player, int startSystemId, Vector startPosition, int targetSystemId, Vector targetPosition)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		RequestBestPath(client,
		    {.position = startPosition, .system = static_cast<uint>(startSystemId)},
		    {.position = targetPosition, .system = static_cast<uint>(targetSystemId)});
		return {};
	}
} // namespace Hk::Player
