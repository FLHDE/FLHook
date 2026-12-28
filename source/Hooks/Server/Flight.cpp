#include "Hooks/Interface.hpp"
#include "Fixes/Fixes.hpp"

namespace IServerImplHook
{
	/**
	 * @brief Kicks players whose position can't be right, because it could crash the server.
	 * @param updateInfo The position and the speed.
	 * @param client The player.
	 * @return False if the server must not get to know the position.
	 */
	static bool BeforeSPObjUpdate(const SSPObjUpdateInfo& updateInfo, ClientId client)
	{
		// A position that is no number
		if (isnan(updateInfo.vPos.x) || isnan(updateInfo.vPos.y) || isnan(updateInfo.vPos.z) || isnan(updateInfo.vDir.w) || isnan(updateInfo.vDir.x) ||
		    isnan(updateInfo.vDir.y) || isnan(updateInfo.vDir.z) || isnan(updateInfo.fThrottle))
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("NAN found in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		// A direction whose length is not about 1
		if (float square = updateInfo.vDir.w * updateInfo.vDir.w + updateInfo.vDir.x * updateInfo.vDir.x + updateInfo.vDir.y * updateInfo.vDir.y +
		        updateInfo.vDir.z * updateInfo.vDir.z;
		    square > 1.21f || square < 0.81f)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Non-normalized quaternion found in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		// A position far outside of every system
		if (abs(updateInfo.vPos.x) > 1e7f || abs(updateInfo.vPos.y) > 1e7f || abs(updateInfo.vPos.z) > 1e7f)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Ship position out of bounds in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		return true;
	}

	/** @brief Called when a player tells the server where their ship is. */
	void __stdcall SPObjUpdate(SSPObjUpdateInfo const& updateInfo, ClientId client)
	{
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPObjUpdate, updateInfo, client);
		CHECK_FOR_DISCONNECT;
		if (!BeforeSPObjUpdate(updateInfo, client))
			return;
		if (!skip)
		{
			Fixes::SetThrottle(updateInfo);
			CALL_SERVER(Server.SPObjUpdate(updateInfo, client));
		}
		CallPluginsAfter(HookedCall::IServerImpl__SPObjUpdate, updateInfo, client);
	}

	/**
	 * @brief Remembers whether the engine of a player is on.
	 * @param client The player.
	 * @param equip The piece of equipment.
	 */
	static void BeforeActivateEquip(ClientId client, const XActivateEquip& equip)
	{
		TRY_HOOK
		{
			int remainingHoldSize = 0;
			const auto cargoList = Hk::Player::EnumCargo(client, remainingHoldSize);
			if (cargoList.has_error())
				return;

			for (const auto& cargo : cargoList.value())
			{
				if (cargo.id == equip.sId)
				{
					Archetype::Equipment* equipment = Archetype::GetEquipment(cargo.archId);
					EquipmentType equipmentType = Hk::Client::GetEqType(equipment);

					if (equipmentType == EquipmentType::Engine)
					{
						ClientInfo[client].isEngineKilled = !equip.bActivate;
						if (!equip.bActivate)
						{
							ClientInfo[client].isCruiseActive = false; // the ship drifts now
							Fixes::StopEngine(equip.iSpaceId);
						}
					}
				}
			}
		}
		CATCH_HOOK({})
	}

	/** @brief Called when a player switches a piece of equipment on or off. */
	void __stdcall ActivateEquip(ClientId client, XActivateEquip const& equip)
	{
		LOG_CALL(client, equip);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateEquip, client, equip);
		CHECK_FOR_DISCONNECT;
		BeforeActivateEquip(client, equip);
		if (!skip)
			CALL_SERVER(Server.ActivateEquip(client, equip));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateEquip, client, equip);
	}

	/**
	 * @brief Remembers whether a player uses cruise.
	 * @param client The player.
	 * @param cruise Whether it is on.
	 */
	static void BeforeActivateCruise(ClientId client, const XActivateCruise& cruise)
	{
		TRY_HOOK
		{
			ClientInfo[client].isCruiseActive = cruise.bActivate;
		}
		CATCH_HOOK({})
	}

	/** @brief Called when a player switches cruise on or off. */
	void __stdcall ActivateCruise(ClientId client, XActivateCruise const& cruise)
	{
		LOG_CALL(client, cruise);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateCruise, client, cruise);
		CHECK_FOR_DISCONNECT;
		BeforeActivateCruise(client, cruise);
		if (!skip)
		{
			if (cruise.bActivate)
				Fixes::StartEngineForCruise(client, cruise.ship);
			CALL_SERVER(Server.ActivateCruise(client, cruise));
		}
		CallPluginsAfter(HookedCall::IServerImpl__ActivateCruise, client, cruise);
	}

	/**
	 * @brief Remembers whether a player uses the thruster.
	 * @param client The player.
	 * @param thrusters Whether it is on.
	 */
	static void BeforeActivateThrusters(ClientId client, const XActivateThrusters& thrusters)
	{
		TRY_HOOK
		{
			ClientInfo[client].isThrusterActive = thrusters.bActivate;
		}
		CATCH_HOOK({})
	}

	/** @brief Called when a player switches the thruster on or off. */
	void __stdcall ActivateThrusters(ClientId client, XActivateThrusters const& thrusters)
	{
		LOG_CALL(client, thrusters);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateThrusters, client, thrusters);
		CHECK_FOR_DISCONNECT;
		BeforeActivateThrusters(client, thrusters);
		if (!skip)
			CALL_SERVER(Server.ActivateThrusters(client, thrusters));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateThrusters, client, thrusters);
	}

	/**
	 * @brief Remembers that a player is in a trade lane.
	 * @param client The player.
	 */
	static void BeforeGoTradelane(ClientId client)
	{
		if (client <= MAX_CLIENT_ID && client > 0)
			ClientInfo[client].isInTradelane = true;
	}

	/**
	 * @brief Writes to the log where a player was when a trade lane has crashed.
	 * @param client The player.
	 * @param tradelane The rings.
	 */
	static void HandleFailedGoTradelane(ClientId client, const XGoTradelane& tradelane)
	{
		uint system = 0;
		pub::Player::GetSystem(client, system);
		AddLog(LogType::Normal,
		    LogLevel::Err,
		    ToNarrow(std::format(L"Exception in IServerImpl::GoTradelane charname={} sys=0x{:08X} arch=0x{:08X} arch2=0x{:08X}",
		        Hk::Client::GetCharacterNameByID(client).value_or(L""),
		        system,
		        tradelane.iTradelaneSpaceObj1,
		        tradelane.iTradelaneSpaceObj2)));
	}

	/** @brief Called when a player enters a trade lane. */
	void __stdcall GoTradelane(ClientId client, XGoTradelane const& tradelane)
	{
		LOG_CALL(client, tradelane);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__GoTradelane, client, tradelane);
		BeforeGoTradelane(client);
		if (!skip)
			CALL_SERVER_OR(HandleFailedGoTradelane(client, tradelane), Server.GoTradelane(client, tradelane));
		CallPluginsAfter(HookedCall::IServerImpl__GoTradelane, client, tradelane);
	}

	/**
	 * @brief Remembers that a player is no longer in a trade lane.
	 * @param client The player.
	 */
	static void BeforeStopTradelane(ClientId client, uint, uint, uint)
	{
		if (client <= MAX_CLIENT_ID && client > 0)
			ClientInfo[client].isInTradelane = false;
	}

	/** @brief Called when a player leaves a trade lane. */
	void __stdcall StopTradelane(ClientId client, uint shipId, uint tradelaneRing1, uint tradelaneRing2)
	{
		LOG_CALL(client, shipId, tradelaneRing1, tradelaneRing2);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__StopTradelane, client, shipId, tradelaneRing1, tradelaneRing2);
		BeforeStopTradelane(client, shipId, tradelaneRing1, tradelaneRing2);
		if (!skip)
			CALL_SERVER(Server.StopTradelane(client, shipId, tradelaneRing1, tradelaneRing2));
		CallPluginsAfter(HookedCall::IServerImpl__StopTradelane, client, shipId, tradelaneRing1, tradelaneRing2);
	}

	/**
	 * @brief Tells the admin socket who has left a system.
	 * @param client The player.
	 */
	static void AfterSystemSwitchOutComplete(uint, ClientId client)
	{
		TRY_HOOK
		{
			ProcessEvent(std::format(L"switchout char={} id={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client)),
			    client,
			    Hk::Client::GetPlayerSystem(client).value_or(L"")));
		}
		CATCH_HOOK({})
	}

	/** @brief Called when a player leaves a system. */
	void __stdcall SystemSwitchOutComplete(uint shipId, ClientId client)
	{
		LOG_CALL(shipId, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__SystemSwitchOutComplete, shipId, client))
			CALL_SERVER(Server.SystemSwitchOutComplete(shipId, client));
		AfterSystemSwitchOutComplete(shipId, client);
		CallPluginsAfter(HookedCall::IServerImpl__SystemSwitchOutComplete, shipId, client);
	}

	/**
	 * @brief Tells the admin socket who has arrived in a system.
	 * @param systemId The system.
	 * @param shipId The ship.
	 */
	static void AfterJumpInComplete(uint systemId, uint shipId)
	{
		TRY_HOOK
		{
			const auto client = Hk::Client::GetClientIdByShip(shipId);
			if (client.has_error())
				return;

			ProcessEvent(std::format(L"jumpin char={} id={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client.value())),
			    client.value(),
			    Hk::Client::GetSystemNickByID(systemId).value_or(L"")));
		}
		CATCH_HOOK({})
	}

	/** @brief Called when a player arrives in a system. */
	void __stdcall JumpInComplete(uint systemId, uint shipId)
	{
		LOG_CALL(systemId, shipId);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__JumpInComplete, systemId, shipId))
		{
			CALL_SERVER(Server.JumpInComplete(systemId, shipId));
			Fixes::StopAfterJump(shipId);
		}
		AfterJumpInComplete(systemId, shipId);
		CallPluginsAfter(HookedCall::IServerImpl__JumpInComplete, systemId, shipId);
	}

	/** @brief Called when a player fires a weapon. */
	void __stdcall FireWeapon(ClientId client, XFireWeaponInfo const& weaponInfo)
	{
		LOG_CALL(client, weaponInfo);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__FireWeapon, client, weaponInfo);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.FireWeapon(client, weaponInfo));
		CallPluginsAfter(HookedCall::IServerImpl__FireWeapon, client, weaponInfo);
	}

	/**
	 * @brief Remembers which player was hit, because the function for the damage does not get to know that.
	 * @param collisionInfo What was hit by what.
	 */
	static void BeforeSPMunitionCollision(const SSPMunitionCollisionInfo& collisionInfo, uint)
	{
		TRY_HOOK
		{
			const auto isClient = Hk::Client::GetClientIdByShip(collisionInfo.dwTargetShip);
			if (isClient.has_value())
				CoreGlobals::Get()->damageToClientId = isClient.value();
		}
		CATCH_HOOK({})
	}

	/** @brief Called when a shot of a player hits something. */
	void __stdcall SPMunitionCollision(SSPMunitionCollisionInfo const& collisionInfo, ClientId client)
	{
		LOG_CALL(collisionInfo, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPMunitionCollision, collisionInfo, client);
		CHECK_FOR_DISCONNECT;
		BeforeSPMunitionCollision(collisionInfo, client);
		if (!skip)
			CALL_SERVER(Server.SPMunitionCollision(collisionInfo, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPMunitionCollision, collisionInfo, client);
	}

	/** @brief Called when a player collides with something. */
	void __stdcall SPObjCollision(SSPObjCollisionInfo const& collisionInfo, ClientId client)
	{
		LOG_CALL(collisionInfo, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPObjCollision, collisionInfo, client);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.SPObjCollision(collisionInfo, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPObjCollision, collisionInfo, client);
	}
} // namespace IServerImplHook
