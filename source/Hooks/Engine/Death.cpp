#include "Hooks/Engine/Engine.hpp"
#include "Features/DeathMessages.hpp"

namespace IEngineHook
{
	/**
	 * @brief Called by Naked__ShipDestroyed before a ship disappears.
	 * @param dmgList The damage.
	 * @param ecx The ship.
	 * @param kill 1 if it was destroyed, and 0 if it disappears for another reason.
	 */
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
				{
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

				ClientInfo[client].ship = 0;
			}
		}
		CATCH_HOOK({})
	}

	FARPROC g_OldShipDestroyed;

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
