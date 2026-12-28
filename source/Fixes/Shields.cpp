#include "Fixes/Fixes.hpp"

namespace Fixes
{
	/** @brief Tells a player about the shield of something that has just come into view, because the game forgets to do that. */
	void SendShield(ClientId client, uint spaceId)
	{
		TRY_HOOK
		{
			auto* object = FLHookConfig::GetConst()->fixes.syncShields ? FindObject(spaceId) : nullptr;
			const auto* shield = object ? GetEquipment(*object).FindFirst(CEquip::Shield) : nullptr;
			if (!shield)
				return;

			if (!shield->IsActive())
			{
				XActivateEquip equip {spaceId, shield->GetID(), false};
				GetClientInterface()->Send_FLPACKET_COMMON_ACTIVATEEQUIP(client, equip);
			}

			// If the shield does not recharge, the player would see a full one forever
			if (shield->GetHitPoints() != shield->GetMaxHitPoints())
			{
				DamageList damage;
				damage.add_damage_entry(shield->GetID(), shield->GetHitPoints(), static_cast<DamageEntry::SubObjFate>(0));
				GetClientInterface()->Send_FLPACKET_SERVER_DAMAGEOBJECT(client, spaceId, damage);
			}
		}
		CATCH_HOOK({})
	}
} // namespace Fixes
