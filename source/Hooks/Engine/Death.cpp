#include "Hooks/Engine/Engine.hpp"
#include "Features/DeathMessages.hpp"

namespace IEngineHook
{
	/**************************************************************************************************************
	Called when ship was destroyed
	**************************************************************************************************************/

	void __stdcall ShipDestroyed(DamageList* dmgList, DWORD* ecx, uint kill)
	{
		CallPluginsBefore(HookedCall::IEngine__ShipDestroyed, dmgList, ecx, kill);

		TRY_HOOK
		{
			if (kill == 1)
			{
				auto* cship = GetObjectOf(ecx);
				ClientId client = cship->GetOwnerPlayer();

				if (client)
				{ // a player was killed
					DamageList dmg;
					try
					{
						dmg = *dmgList;
					}
					catch (...)
					{
						return;
					}

					AnnounceDeath(client, dmg);
				}

				ClientInfo[client].shipOld = ClientInfo[client].ship;
				ClientInfo[client].ship = 0;
			}
		}
		CATCH_HOOK({})
	}

	FARPROC g_OldShipDestroyed;

	/// The game gives this function only two arguments. The damage is what its caller has on the stack behind them.
	__declspec(naked) void Naked__ShipDestroyed()
	{
		__asm {
        mov eax, [esp+0Ch]
        mov edx, [esp+4]
        push ecx
        push edx
        push ecx
        push eax
        call ShipDestroyed
        pop ecx
        mov eax, [g_OldShipDestroyed]
        jmp eax
		}
	}

	/**************************************************************************************************************
	Called when base was destroyed
	**************************************************************************************************************/

	void BaseDestroyed(uint objectId, ClientId clientBy)
	{
		CallPluginsBefore(HookedCall::IEngine__BaseDestroyed, objectId, clientBy);

		uint baseId = 0;
		pub::SpaceObj::GetDockingTarget(objectId, baseId);
		const std::wstring baseName = baseId ? Hk::Client::GetBaseNickByID(baseId).value_or(L"") : L"";
		const auto* killer = ToWCharSafe(Players.GetActiveCharacterName(clientBy));
		ProcessEvent(std::format(L"basedestroy basename={} basehash={} solarhash={} by={}", baseName, objectId, baseId, killer));
	}

} // namespace IEngineHook
