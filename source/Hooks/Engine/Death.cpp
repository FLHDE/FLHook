#include "Hooks/Engine/Engine.hpp"
#include "Features/DeathMessages.hpp"

namespace IEngineHook
{
	/**
	 * @brief Copies the damage of a ship, because it is gone soon.
	 * @param damageList The damage.
	 * @return The copy, or nothing if the damage can't be read.
	 */
	static std::optional<DamageList> CopyDamage(const DamageList* damageList)
	{
		try
		{
			return *damageList;
		}
		catch (...)
		{
			return std::nullopt;
		}
	}

	/**
	 * @brief Called by NakedShipDestroyed before a ship disappears.
	 * @param damageList The damage.
	 * @param inspect The ship.
	 * @param kill 1 if it was destroyed, and 0 if it disappears for another reason.
	 */
	void __stdcall ShipDestroyed(DamageList* damageList, DWORD* inspect, uint kill)
	{
		CallPluginsBefore(HookedCall::IEngine__ShipDestroyed, damageList, inspect, kill);

		TRY_HOOK
		{
			if (kill == 1)
			{
				if (const ClientId client = GetObjectOf(inspect)->GetOwnerPlayer())
				{
					if (const auto damage = CopyDamage(damageList))
						AnnounceDeath(client, *damage);
					ClientInfo[client].ship = 0;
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
