#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	int __cdecl DockCall(const uint& shipId, const uint& spaceId, int dockPortIndex, DOCK_HOST_RESPONSE response)
	{
		// If dockPortIndex is -1, the response is 2 (denied), 3 (somebody else is docking there) or 5 (the ship is not docking anymore, for example because the
		// player has canceled it). Otherwise, the ship can dock: the response is 4, and dockPortIndex is the number of the docking point, starting with 0.

		if (CallPluginsBefore(HookedCall::IEngine__DockCall, shipId, spaceId, dockPortIndex, response))
			return 0;

		int retVal = 0;
		TRY_HOOK
		{
			if (FLHookConfig::c()->messages.dockingMessages && response == PROCEED_DOCK)
			{
				const auto client = Hk::Client::GetClientIdByShip(shipId);
				if (client.has_value())
				{
					std::wstring wscMsg = L"Traffic control alert: %player has requested to dock";
					wscMsg = ReplaceStr(wscMsg, L"%player", ToWChar(Players.GetActiveCharacterName(client.value())));
					PrintLocalUserCmdText(client.value(), wscMsg, 15000);
				}
			}
			retVal = pub::SpaceObj::Dock(shipId, spaceId, dockPortIndex, response);
		}
		CATCH_HOOK({})

		CallPluginsAfter(HookedCall::IEngine__DockCall, shipId, spaceId, dockPortIndex, response);

		return retVal;
	}

	bool __fastcall LaunchPosition(CEqObj& obj, void*, Vector& position, Matrix& orientation, int dock)
	{
		uint spaceId = obj.get_id();
		auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IEngine__LaunchPosition, spaceId, obj, position, orientation, dock);
		if (skip)
			return retVal;

		return obj.launch_pos(position, orientation, dock);
	}
} // namespace IEngineHook
