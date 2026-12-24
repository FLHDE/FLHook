#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	cpp::result<const BaseId, Error> GetCurrentBase(const std::variant<uint, std::wstring>& player)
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

	cpp::result<const SystemId, Error> GetSystem(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint system = 0;
		pub::Player::GetSystem(client, system);
		if (!system)
			return cpp::fail(Error::InvalidSystem);

		return system;
	}

	std::string GetPlayerSystemS(ClientId client)
	{
		uint iSystemId = 0;
		pub::Player::GetSystem(client, iSystemId);
		char szSystemname[1024] = "";
		pub::GetSystemNickname(szSystemname, sizeof(szSystemname), iSystemId);
		return szSystemname;
	}

	cpp::result<const uint, Error> GetSystemByNickname(std::variant<std::string, std::wstring> nickname)
	{
		uint system = 0;
		const std::string nick = nickname.index() == 0 ? std::get<std::string>(nickname) : wstos(std::get<std::wstring>(nickname));
		pub::GetSystemID(system, nick.c_str());
		if (!system)
			return cpp::fail(Error::InvalidSystem);

		return system;
	}

	/// Return true if this player is within the specified distance of any other player.
	bool IsInRange(ClientId client, float fDistance)
	{
		const auto lstMembers = GetGroupMembers(ToWChar(Players.GetActiveCharacterName(client)));
		if (lstMembers.has_error())
		{
			return false;
		}

		uint ship = 0;
		pub::Player::GetShip(client, ship);

		Vector pos {};
		Matrix rot {};
		pub::SpaceObj::GetLocation(ship, pos, rot);

		uint iSystem = 0;
		pub::Player::GetSystem(client, iSystem);

		// For all players in system...
		PlayerData* playerDb = nullptr;
		while ((playerDb = Players.traverse_active(playerDb)))
		{
			// Get the this player's current system and location in the system.
			ClientId client2 = playerDb->iOnlineId;
			uint iSystem2 = 0;
			pub::Player::GetSystem(client2, iSystem2);
			if (iSystem != iSystem2)
				continue;

			uint ship2 = 0;
			pub::Player::GetShip(client2, ship2);

			Vector pos2 {};
			Matrix rot2 {};
			pub::SpaceObj::GetLocation(ship2, pos2, rot2);

			// Ignore players who are in your group.
			bool bGrouped = false;
			for (auto& gm : lstMembers.value())
			{
				if (gm.client == client2)
				{
					bGrouped = true;
					break;
				}
			}
			if (bGrouped)
				continue;

			// Is player within the specified range of the sending char.
			if (Hk::Math::Distance3D(pos, pos2) < fDistance)
				return true;
		}
		return false;
	}

	cpp::result<void, Error> Beam(const std::variant<uint, std::wstring>& player, const std::variant<uint, std::wstring>& baseVar)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);
		uint baseId = 0;

		// check if ship in space
		if (const auto ship = Hk::Player::GetShip(client); ship.has_error())
		{
			return cpp::fail(ship.error());
		}

		// if basename was passed as string
		if (baseVar.index() == 1)
		{
			const std::string baseName = wstos(std::get<std::wstring>(baseVar));

			// get base id
			if (pub::GetBaseID(baseId, baseName.c_str()) == -4)
			{
				return cpp::fail(Error::InvalidBaseName);
			}
		}
		else
		{
			baseId = std::get<uint>(baseVar);
		}

		if (std::ranges::find(FLHookConfig::c()->general.noBeamBasesHashed, baseId) != FLHookConfig::c()->general.noBeamBasesHashed.end())
		{
			return cpp::fail(Error::InvalidBaseName);
		}

		uint iSysId = 0;
		pub::Player::GetSystem(client, iSysId);
		const Universe::IBase* base = Universe::get_base(baseId);

		if (!base)
		{
			return cpp::fail(Error::InvalidBase);
		}

		pub::Player::ForceLand(client, baseId); // beam

		// if not in the same system, emulate F1 charload
		if (base->systemId != iSysId)
		{
			Server.BaseEnter(baseId, client);
			Server.BaseExit(baseId, client);
			auto fileName = Client::GetCharFileName(client);
			if (fileName.has_error())
			{
				return cpp::fail(fileName.error());
			}
			const std::wstring newFile = fileName.value() + L".fl";
			CHARACTER_ID cId;
			strcpy_s(cId.szCharFilename, wstos(newFile.substr(0, 14)).c_str());
			Server.CharacterSelect(cId, client);
		}

		return {};
	}

	/** Move the client to the specified location */
	void RelocateClient(ClientId client, Vector vDestination, const Matrix& mOrientation)
	{
		Quaternion qRotation = Math::MatrixToQuaternion(mOrientation);

		FLPACKET_LAUNCH pLaunch {};
		pLaunch.ship = ClientInfo[client].ship;
		pLaunch.iBase = 0;
		pLaunch.iState = 0xFFFFFFFF;
		pLaunch.fRotate[0] = qRotation.w;
		pLaunch.fRotate[1] = qRotation.x;
		pLaunch.fRotate[2] = qRotation.y;
		pLaunch.fRotate[3] = qRotation.z;
		pLaunch.fPos[0] = vDestination.x;
		pLaunch.fPos[1] = vDestination.y;
		pLaunch.fPos[2] = vDestination.z;

		HookClient->Send_FLPACKET_SERVER_LAUNCH(client, pLaunch);

		uint iSystem = 0;
		pub::Player::GetSystem(client, iSystem);
		pub::SpaceObj::Relocate(ClientInfo[client].ship, iSystem, vDestination, mOrientation);
	}

	/** Dock the client immediately. Plugins can forbid this, the same as when players dock by themselves. */
	cpp::result<void, Error> InstantDock(ClientId client, uint iDockObj)
	{
		RETURN_IF_OFFLINE(client);

		uint ship = 0;
		pub::Player::GetShip(client, ship);
		if (!ship)
			return cpp::fail(Error::PlayerNotInSpace);

		uint iSystem = 0;
		uint iSystem2 = 0;
		pub::SpaceObj::GetSystem(ship, iSystem);
		pub::SpaceObj::GetSystem(iDockObj, iSystem2);
		if (iSystem != iSystem2)
		{
			return cpp::fail(Error::PlayerNotInSpace);
		}

		int dockPortIndex = 0;
		DOCK_HOST_RESPONSE response = PROCEED_DOCK;
		if (CallPluginsBefore(HookedCall::IEngine__DockCall, std::as_const(ship), std::as_const(iDockObj), dockPortIndex, response))
			return cpp::fail(Error::DockingDenied);

		try
		{
			pub::SpaceObj::InstantDock(ship, iDockObj, 1);
		}
		catch (...)
		{
			return cpp::fail(Error::PlayerNotInSpace);
		}

		return {};
	}

	cpp::result<int, Error> SendBestPath(const std::variant<uint, std::wstring>& player, int iStartSysId, Vector vStartPos, int iTargetSysId, Vector vTargetPos)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		BestPathInfo bpi {};
		bpi.iWaypointStartIndex = 1; // Use 1 as start index so the waypoints of the player get overwritten
		bpi.iStartSysId = iStartSysId;
		bpi.vStartPos = vStartPos;
		bpi.iTargetSysId = iTargetSysId;
		bpi.vTargetPos = vTargetPos;
		bpi.iDunno1 = 2;
		bpi.bDunno2 = 0;
		bpi.iDunno3 = 0;
		bpi.iDunno4 = 0;

		// The original asm code sets 52 as size for the struct. So better hard code it instead of sizeof in case someone messes up the struct in a commit.
		Server.RequestBestPath(client, reinterpret_cast<uchar*>(&bpi), 52);

		return {};
	}
} // namespace Hk::Player
