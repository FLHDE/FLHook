#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{

	/**
	 * @brief Called by NakedDisconnectPacketSent when a player leaves. The ship stays for a while if the settings say so.
	 * @param client The player.
	 * @return 0 if the player must not disappear yet.
	 */
	int __stdcall DisconnectPacketSent(ClientId client)
	{
		TRY_HOOK
		{
			uint ship = 0;
			pub::Player::GetShip(client, ship);
			if (FLHookConfig::Get()->general.disconnectDelay && ship)
			{
				ClientInfo[client].f1DisconnectTime = Hk::Time::GetUnixMiliseconds() + FLHookConfig::Get()->general.disconnectDelay;
				return 0; // the server doesn't get to know it yet
			}
		}
		CATCH_HOOK({})

		return 1;
	}

	FARPROC originalDisconnectPacketSent;

	/** @brief Calls DisconnectPacketSent before the function of the game, and leaves that out if the player must not disappear yet. */
	__declspec(naked) void NakedDisconnectPacketSent()
	{
		__asm {
        pushad 
        mov eax, [esi+0x68]
        push eax
        call DisconnectPacketSent
        cmp eax, 0
        jz suppress
        popad
        jmp [originalDisconnectPacketSent]
suppress:
        popad
        mov eax, [dalibDll]
        add eax, 0x49C6
        jmp eax
		}
	}

} // namespace IEngineHook
