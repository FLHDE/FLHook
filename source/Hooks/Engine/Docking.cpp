#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{
	int __cdecl DockCall(const uint& shipId, const uint& spaceId, int dockPortIndex, DOCK_HOST_RESPONSE response)
	{
		//	dockPortIndex == -1, response -> 2 --> Dock Denied!
		//	dockPortIndex == -1, response -> 3 --> Dock in Use
		//	dockPortIndex != -1, response -> 4 --> Dock ok, proceed (dockPortIndex starts from 0 for docking point 1)
		//	dockPortIndex == -1, response -> 5 --> The ship is not docking anymore, for example because the player has cancelled it

		if (CallPluginsBefore(HookedCall::IEngine__DockCall, shipId, spaceId, dockPortIndex, response))
			return 0;

		int retVal = 0;
		TRY_HOOK
		{
			// Print out a message when a player ship docks.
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
			// Actually dock
			retVal = pub::SpaceObj::Dock(shipId, spaceId, dockPortIndex, response);
		}
		CATCH_HOOK({})

		CallPluginsAfter(HookedCall::IEngine__DockCall, shipId, spaceId, dockPortIndex, response);

		return retVal;
	}

	FARPROC g_OldLaunchPosition;

	bool __stdcall LaunchPosition(uint spaceId, struct CEqObj& obj, Vector& position, Matrix& orientation, int dock)
	{
		auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IEngine__LaunchPosition, spaceId, obj, position, orientation, dock);
		if (skip)
			return retVal;

		return obj.launch_pos(position, orientation, dock);
	}

	__declspec(naked) void Naked__LaunchPosition()
	{
		__asm { 
        push ecx // 4
        push [esp+8+8] // 8
        push [esp+12+4] // 12
        push [esp+16+0] // 16
        push ecx
        push [ecx+176]
        call LaunchPosition	
        pop ecx
        ret 0x0C
		}
	}
} // namespace IEngineHook
