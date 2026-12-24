#include "Hooks/Engine/Engine.hpp"
#include "Features/PlayerDamage.hpp"

EXPORT uint g_DmgTo = 0;
EXPORT uint g_DmgToSpaceId = 0;

bool g_NonGunHitsBase = false;
float g_LastHitPts;

namespace IEngineHook
{
	/// Stores who is hit, because AddDamageEntry cannot find that out.
	static void SetTarget(const char* inspect)
	{
		const auto* target = GetObjectOf(inspect);
		g_DmgTo = target->GetOwnerPlayer();
		g_DmgToSpaceId = target->get_id();
	}

	/**************************************************************************************************************
	Called when a torp/missile/mine/wasp hits a ship
	**************************************************************************************************************/

	/// Returns 1 if the hit has no effect
	static int CheckGuidedHit(char* ecx, char* p1, DamageList* dmgList)
	{
		auto [rval, skip] = CallPluginsBefore<int>(HookedCall::IEngine__GuidedHit, ecx, p1, dmgList);
		if (skip)
			return rval;

		TRY_HOOK
		{
			SetTarget(ecx);
			if (const ClientId client = g_DmgTo)
			{ // a player was hit
				uint inflictorShip = 0;
				memcpy(&inflictorShip, p1 + 4, 4);
				const auto clientInflictor = Hk::Client::GetClientIdByShip(inflictorShip);
				if (clientInflictor.has_error())
					return 0; // hit by npc

				if (!AllowPlayerDamage(clientInflictor.value(), client))
					return 1;

				if (FLHookConfig::i()->general.changeCruiseDisruptorBehaviour &&
				    ((dmgList->get_cause() == DamageCause::CruiseDisrupter || dmgList->get_cause() == DamageCause::UnkDisrupter) &&
				        !ClientInfo[client].bCruiseActivated))
				{
					dmgList->set_cause(DamageCause::DummyDisrupter); // change to sth else, so client won't recognize it as a disruptor
				}
			}
		}
		CATCH_HOOK({})

		return 0;
	}

	FARPROC g_OldGuidedHit;

	int __fastcall GuidedHit(char* inspect, void*, char* missile, DamageList* damage)
	{
		if (CheckGuidedHit(inspect, missile, damage) == 1)
			return 1;
		return CallMember<int>(g_OldGuidedHit, inspect, missile, damage);
	}

	/**************************************************************************************************************
	Called when ship was damaged
	The game doesn't tell here which ship it is, so the functions that are called before this one store it in g_DmgTo.
	**************************************************************************************************************/

	void __fastcall AddDamageEntry(DamageList* dmgList, void*, unsigned short subObjId, float hitPts, enum DamageEntry::SubObjFate fate)
	{
		if (CallPluginsBefore(HookedCall::IEngine__AddDamageEntry, dmgList, subObjId, hitPts, fate))
			return;

		// check if we got damaged by a cd with changed behaviour
		if (dmgList->get_cause() == DamageCause::DummyDisrupter)
		{
			// check if player should be protected (f.e. in a docking cut scene)
			bool unk1 = false;
			bool unk2 = false;
			float unk = 0;
			pub::SpaceObj::GetInvincible(ClientInfo[g_DmgTo].ship, unk1, unk2, unk);
			// if so, suppress the damage
			if (unk1 && unk2)
				return;
		}

		if (g_NonGunHitsBase && (dmgList->get_cause() == DamageCause::CruiseDisrupter))
		{
			const float damage = g_LastHitPts - hitPts;
			hitPts = g_LastHitPts - damage * FLHookConfig::i()->general.torpMissileBaseDamageMultiplier;
			hitPts = std::max<float>(hitPts, 0);
		}

		bool allowDamage = true; // npcs always do damage
		if (dmgList->is_inflictor_a_player() && g_DmgTo)
		{
			// lets see if player should do damage to other player
			const auto dmgFrom = Hk::Client::GetClientIdByShip(dmgList->get_inflictor_id());
			allowDamage = dmgFrom.has_value() && AllowPlayerDamage(dmgFrom.value(), g_DmgTo);
		}

		if (allowDamage)
			dmgList->add_damage_entry(subObjId, hitPts, fate);

		TRY_HOOK
		{
			// check for base kill (when hull health = 0)
			if (hitPts == 0 && subObjId == 1)
			{
				uint type = 0;
				pub::SpaceObj::GetType(g_DmgToSpaceId, type);
				const auto clientKiller = Hk::Client::GetClientIdByShip(dmgList->get_inflictor_id());
				if (clientKiller.has_value() && type & (OBJ_DOCKING_RING | OBJ_STATION | OBJ_WEAPONS_PLATFORM))
					BaseDestroyed(g_DmgToSpaceId, clientKiller.value());
			}

			if (g_DmgTo && subObjId == 1) // only save hits on the hull (subObjId=1)
			{
				ClientInfo[g_DmgTo].dmgLast = *dmgList;
			}
		}
		CATCH_HOOK({})

		CallPluginsAfter(HookedCall::IEngine__AddDamageEntry, dmgList, subObjId, hitPts, fate);

		g_DmgTo = 0;
		g_DmgToSpaceId = 0;
	}

	/**************************************************************************************************************
	Called when ship was damaged
	**************************************************************************************************************/

	static void BeforeDamage(char* inspect)
	{
		CallPluginsBefore(HookedCall::IEngine__DamageHit, inspect);

		TRY_HOOK
		{
			SetTarget(inspect);
		}
		CATCH_HOOK({})
	}

	FARPROC g_OldDamageHit;
	FARPROC g_OldDamageHit2;

	int __fastcall DamageHit(char* inspect, void*, uint hitPoints, DamageList* damage)
	{
		BeforeDamage(inspect);
		return CallMember<int>(g_OldDamageHit, inspect, hitPoints, damage);
	}

	int __fastcall DamageHit2(char* inspect, void*, void* equipment, uint hitPoints, DamageList* damage)
	{
		BeforeDamage(inspect);
		return CallMember<int>(g_OldDamageHit2, inspect, equipment, hitPoints, damage);
	}

	/**************************************************************************************************************
	Called when a missile, torpedo or mine hits a base
	**************************************************************************************************************/

	FARPROC g_OldNonGunWeaponHitsBase;

	int __fastcall NonGunWeaponHitsBase(char* inspect, void*, char* missile, DamageList* damage)
	{
		g_LastHitPts = GetObjectOf(inspect)->get_hit_pts();

		g_NonGunHitsBase = true;
		const int result = CallMember<int>(g_OldNonGunWeaponHitsBase, inspect, missile, damage);
		g_NonGunHitsBase = false;
		return result;
	}
} // namespace IEngineHook
