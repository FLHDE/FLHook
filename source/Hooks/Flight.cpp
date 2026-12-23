#include "Hooks/Interface.hpp"

namespace IServerImplHook
{
	static bool SPObjUpdate__Inner(const SSPObjUpdateInfo& ui, ClientId client)
	{
		// NAN check
		if (isnan(ui.vPos.x) || isnan(ui.vPos.y) || isnan(ui.vPos.z) || isnan(ui.vDir.w) || isnan(ui.vDir.x) || isnan(ui.vDir.y) || isnan(ui.vDir.z) ||
		    isnan(ui.fThrottle))
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("NAN found in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		// Denormalized check
		if (float n = ui.vDir.w * ui.vDir.w + ui.vDir.x * ui.vDir.x + ui.vDir.y * ui.vDir.y + ui.vDir.z * ui.vDir.z; n > 1.21f || n < 0.81f)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Non-normalized quaternion found in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		// Far check
		if (abs(ui.vPos.x) > 1e7f || abs(ui.vPos.y) > 1e7f || abs(ui.vPos.z) > 1e7f)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Ship position out of bounds in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		return true;
	}

	void __stdcall SPObjUpdate(SSPObjUpdateInfo const& ui, ClientId client)
	{
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPObjUpdate, ui, client);
		CHECK_FOR_DISCONNECT;
		if (!SPObjUpdate__Inner(ui, client))
			return;
		if (!skip)
			CALL_SERVER(Server.SPObjUpdate(ui, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPObjUpdate, ui, client);
	}

	static void ActivateEquip__Inner(ClientId client, const XActivateEquip& aq)
	{
		TRY_HOOK
		{
			int _;
			const auto lstCargo = Hk::Player::EnumCargo(client, _);

			for (auto& cargo : lstCargo.value())
			{
				if (cargo.iId == aq.sId)
				{
					Archetype::Equipment* eq = Archetype::GetEquipment(cargo.iArchId);
					EquipmentType eqType = Hk::Client::GetEqType(eq);

					if (eqType == ET_ENGINE)
					{
						ClientInfo[client].bEngineKilled = !aq.bActivate;
						if (!aq.bActivate)
							ClientInfo[client].bCruiseActivated = false; // enginekill enabled
					}
				}
			}
		}
		CATCH_HOOK({})
	}

	void __stdcall ActivateEquip(ClientId client, XActivateEquip const& aq)
	{
		LOG_CALL(client, aq);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateEquip, client, aq);
		CHECK_FOR_DISCONNECT;
		ActivateEquip__Inner(client, aq);
		if (!skip)
			CALL_SERVER(Server.ActivateEquip(client, aq));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateEquip, client, aq);
	}

	static void ActivateCruise__Inner(ClientId client, const XActivateCruise& ac)
	{
		TRY_HOOK
		{
			ClientInfo[client].bCruiseActivated = ac.bActivate;
		}
		CATCH_HOOK({})
	}

	void __stdcall ActivateCruise(ClientId client, XActivateCruise const& ac)
	{
		LOG_CALL(client, ac);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateCruise, client, ac);
		CHECK_FOR_DISCONNECT;
		ActivateCruise__Inner(client, ac);
		if (!skip)
			CALL_SERVER(Server.ActivateCruise(client, ac));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateCruise, client, ac);
	}

	static void ActivateThrusters__Inner(ClientId client, const XActivateThrusters& at)
	{
		TRY_HOOK
		{
			ClientInfo[client].bThrusterActivated = at.bActivate;
		}
		CATCH_HOOK({})
	}

	void __stdcall ActivateThrusters(ClientId client, XActivateThrusters const& at)
	{
		LOG_CALL(client, at);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateThrusters, client, at);
		CHECK_FOR_DISCONNECT;
		ActivateThrusters__Inner(client, at);
		if (!skip)
			CALL_SERVER(Server.ActivateThrusters(client, at));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateThrusters, client, at);
	}

	static void GoTradelane__Inner(ClientId client, const XGoTradelane& gtl)
	{
		if (client <= MaxClientId && client > 0)
			ClientInfo[client].bTradelane = true;
	}

	static void GoTradelane__Catch(ClientId client, const XGoTradelane& gtl)
	{
		uint system;
		pub::Player::GetSystem(client, system);
		AddLog(LogType::Normal,
		    LogLevel::Err,
		    wstos(std::format(L"Exception in IServerImpl::GoTradelane charname={} sys=0x{:08X} arch=0x{:08X} arch2=0x{:08X}",
		        Hk::Client::GetCharacterNameByID(client).value(),
		        system,
		        gtl.iTradelaneSpaceObj1,
		        gtl.iTradelaneSpaceObj2)));
	}

	void __stdcall GoTradelane(ClientId client, XGoTradelane const& gt)
	{
		LOG_CALL(client, gt);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__GoTradelane, client, gt);
		GoTradelane__Inner(client, gt);
		if (!skip)
			CALL_SERVER_OR(GoTradelane__Catch(client, gt), Server.GoTradelane(client, gt));
		CallPluginsAfter(HookedCall::IServerImpl__GoTradelane, client, gt);
	}

	static void StopTradelane__Inner(ClientId client, uint, uint, uint)
	{
		if (client <= MaxClientId && client > 0)
			ClientInfo[client].bTradelane = false;
	}

	void __stdcall StopTradelane(ClientId client, uint shipId, uint tradelaneRing1, uint tradelaneRing2)
	{
		LOG_CALL(client, shipId, tradelaneRing1, tradelaneRing2);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__StopTradelane, client, shipId, tradelaneRing1, tradelaneRing2);
		StopTradelane__Inner(client, shipId, tradelaneRing1, tradelaneRing2);
		if (!skip)
			CALL_SERVER(Server.StopTradelane(client, shipId, tradelaneRing1, tradelaneRing2));
		CallPluginsAfter(HookedCall::IServerImpl__StopTradelane, client, shipId, tradelaneRing1, tradelaneRing2);
	}

	static void SystemSwitchOutComplete__InnerAfter(uint, ClientId client)
	{
		TRY_HOOK
		{
			const auto system = Hk::Client::GetPlayerSystem(client);
			ProcessEvent(std::format(L"switchout char={} id={} system={}", ToWCharSafe(Players.GetActiveCharacterName(client)), client, system.value()));
		}
		CATCH_HOOK({})
	}

	void __stdcall SystemSwitchOutComplete(uint shipId, ClientId client)
	{
		LOG_CALL(shipId, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__SystemSwitchOutComplete, shipId, client))
			CALL_SERVER(Server.SystemSwitchOutComplete(shipId, client));
		SystemSwitchOutComplete__InnerAfter(shipId, client);
		CallPluginsAfter(HookedCall::IServerImpl__SystemSwitchOutComplete, shipId, client);
	}

	static void JumpInComplete__InnerAfter(uint systemId, uint shipId)
	{
		TRY_HOOK
		{
			const auto client = Hk::Client::GetClientIdByShip(shipId);
			if (client.has_error())
				return;

			// event
			ProcessEvent(std::format(L"jumpin char={} id={} system={}",
			    ToWCharSafe(Players.GetActiveCharacterName(client.value())),
			    client.value(),
			    Hk::Client::GetSystemNickByID(systemId).value()));
		}
		CATCH_HOOK({})
	}

	void __stdcall JumpInComplete(uint systemId, uint shipId)
	{
		LOG_CALL(systemId, shipId);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__JumpInComplete, systemId, shipId))
			CALL_SERVER(Server.JumpInComplete(systemId, shipId));
		JumpInComplete__InnerAfter(systemId, shipId);
		CallPluginsAfter(HookedCall::IServerImpl__JumpInComplete, systemId, shipId);
	}

	void __stdcall FireWeapon(ClientId client, XFireWeaponInfo const& fwi)
	{
		LOG_CALL(client, fwi);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__FireWeapon, client, fwi);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.FireWeapon(client, fwi));
		CallPluginsAfter(HookedCall::IServerImpl__FireWeapon, client, fwi);
	}

	static void SPMunitionCollision__Inner(const SSPMunitionCollisionInfo& mci, uint)
	{
		TRY_HOOK
		{
			const auto isClient = Hk::Client::GetClientIdByShip(mci.dwTargetShip);
			if (isClient.has_value())
				CoreGlobals::i()->damageToClientId = isClient.value();
		}
		CATCH_HOOK({})
	}

	void __stdcall SPMunitionCollision(SSPMunitionCollisionInfo const& mci, ClientId client)
	{
		LOG_CALL(mci, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPMunitionCollision, mci, client);
		CHECK_FOR_DISCONNECT;
		SPMunitionCollision__Inner(mci, client);
		if (!skip)
			CALL_SERVER(Server.SPMunitionCollision(mci, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPMunitionCollision, mci, client);
	}

	void __stdcall SPObjCollision(SSPObjCollisionInfo const& oci, ClientId client)
	{
		LOG_CALL(oci, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPObjCollision, oci, client);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.SPObjCollision(oci, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPObjCollision, oci, client);
	}
} // namespace IServerImplHook
