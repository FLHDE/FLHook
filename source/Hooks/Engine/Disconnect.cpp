#include "Hooks/Engine/Engine.hpp"

namespace IEngineHook
{

	/**
	 * @brief Called by Naked__DisconnectPacketSent when a player leaves. The ship stays for a while if the settings say so.
	 * @param client The player.
	 * @return 0 if the player must not disappear yet.
	 */
	int __stdcall DisconnectPacketSent(ClientId client)
	{
		TRY_HOOK
		{
			uint ship = 0;
			pub::Player::GetShip(client, ship);
			if (FLHookConfig::i()->general.disconnectDelay && ship)
			{
				ClientInfo[client].tmF1TimeDisconnect = Hk::Time::GetUnixMiliseconds() + FLHookConfig::i()->general.disconnectDelay;
				return 0; // the server doesn't get to know it yet
			}
		}
		CATCH_HOOK({})

		return 1;
	}

	FARPROC g_OldDisconnectPacketSent;

	__declspec(naked) void Naked__DisconnectPacketSent()
	{
		__asm {
        pushad 
        mov eax, [esi+0x68]
        push eax
        call DisconnectPacketSent
        cmp eax, 0
        jz suppress
        popad
        jmp [g_OldDisconnectPacketSent]
suppress:
        popad
        mov eax, [hModDaLib]
        add eax, 0x49C6
        jmp eax
		}
	}

} // namespace IEngineHook
