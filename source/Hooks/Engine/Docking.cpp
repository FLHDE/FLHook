#include "Hooks/Engine/Engine.hpp"
#include "Fixes/Fixes.hpp"

namespace IEngineHook
{
	/** @brief Replaces the function that answers a ship that wants to dock, or that docks it. */
	int __cdecl DockCall(const uint& shipId, const uint& spaceId, int dockPortIndex, DOCK_HOST_RESPONSE response)
	{
		// If dockPortIndex is -1, the response is 2 (denied), 3 (somebody else is docking there) or 5 (the ship is not docking anymore, for example because the
		// player has canceled it). Otherwise, the ship can dock: the response is 4, and dockPortIndex is the number of the docking point, starting with 0.

		if (CallPluginsBefore(HookedCall::IEngine__DockCall, shipId, spaceId, dockPortIndex, response))
			return 0;

		int result = 0;
		TRY_HOOK
		{
			if (FLHookConfig::GetConst()->messages.dockingMessages && response == PROCEED_DOCK)
			{
				const auto client = Hk::Client::GetClientIdByShip(shipId);
				if (client.has_value())
				{
					std::wstring message = L"Traffic control alert: %player has requested to dock";
					message = ReplaceStr(message, L"%player", ToWChar(Players.GetActiveCharacterName(client.value())));
					PrintLocalUserCmdText(client.value(), message, 15000);
				}
			}
			result = pub::SpaceObj::Dock(shipId, spaceId, dockPortIndex, response);
			if (response == PROCEED_DOCK)
				Fixes::EndCruiseAtGate(shipId, spaceId);
		}
		CATCH_HOOK({})

		CallPluginsAfter(HookedCall::IEngine__DockCall, shipId, spaceId, dockPortIndex, response);

		return result;
	}

	/** @brief Replaces the function that finds where a ship starts when it leaves a base. */
	bool __fastcall LaunchPosition(CEqObj& obj, void*, Vector& position, Matrix& orientation, int dock)
	{
		uint spaceId = obj.get_id();
		auto [result, skip] = CallPluginsBefore<bool>(HookedCall::IEngine__LaunchPosition, spaceId, obj, position, orientation, dock);
		if (skip)
			return result;

		return obj.launch_pos(position, orientation, dock);
	}
} // namespace IEngineHook
