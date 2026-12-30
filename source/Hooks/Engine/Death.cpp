#include "Hooks/Engine/Engine.hpp"
#include "Features/DeathMessages.hpp"

namespace IEngineHook
{
	/**
	 * @brief Checks whether there is damage where NakedShipDestroyed has found it. If the ship was not destroyed by damage, there is something else.
	 * @param damageList What could be the damage.
	 * @param attacker The ship that has destroyed this one. The damage also has it.
	 * @return True if it is the damage.
	 */
	static bool IsDamage(const DamageList* damageList, uint attacker)
	{
		try
		{
			return damageList->get_inflictor_id() == attacker;
		}
		catch (...)
		{
			return false;
		}
	}

	/**
	 * @brief Called by NakedShipDestroyed before a ship disappears.
	 * @param damageList What could be the damage.
	 * @param inspect The ship.
	 * @param kill 1 if it was destroyed, and 0 if it disappears for another reason.
	 * @param attacker The ship that has destroyed it.
	 */
	void __stdcall ShipDestroyed(DamageList* damageList, DWORD* inspect, uint kill, uint attacker)
	{
		DamageList noDamage;
		if (!IsDamage(damageList, attacker))
			damageList = &noDamage;
		CallPluginsBefore(HookedCall::IEngine__ShipDestroyed, damageList, inspect, kill);

		TRY_HOOK
		{
			if (kill == 1)
			{
				if (const ClientId client = GetObjectOf(inspect)->GetOwnerPlayer())
				{
					AnnounceDeath(client, *damageList);
					ClientInfo[client].ship = 0;
					ClientInfo[client].isRespawning = true;
				}
			}
		}
		CATCH_HOOK({})
	}

	FARPROC originalShipDestroyed;

	/** @brief Calls ShipDestroyed before the function of the game. */
	__declspec(naked) void NakedShipDestroyed()
	{
		__asm {
        mov eax, [esp+0Ch]
        mov edx, [esp+4]
        push ecx
        push [esp+0Ch]
        push edx
        push ecx
        push eax
        call ShipDestroyed
        pop ecx
        mov eax, [originalShipDestroyed]
        jmp eax
		}
	}

	/** @brief Called when a base is destroyed. */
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
