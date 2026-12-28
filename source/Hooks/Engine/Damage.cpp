#include "Hooks/Engine/Engine.hpp"
#include "Features/PlayerDamage.hpp"

EXPORT uint damagedClientId = 0;
EXPORT uint damagedSpaceId = 0;

bool nonGunHitsBase = false;
float lastHitPoints;

namespace IEngineHook
{
	/**
	 * @brief Stores who is hit, because AddDamageEntry cannot find that out.
	 * @param inspect The object that is hit.
	 */
	static void SetTarget(const char* inspect)
	{
		const auto* target = GetObjectOf(inspect);
		damagedClientId = target->GetOwnerPlayer();
		damagedSpaceId = target->get_id();
	}

	/**
	 * @brief Checks whether a missile, torpedo or mine that hits a player has an effect.
	 * @param inspect The object that is hit.
	 * @param missile The missile, torpedo or mine.
	 * @param damageList The damage.
	 * @return 1 if the hit has no effect.
	 */
	static int CheckGuidedHit(char* inspect, char* missile, DamageList* damageList)
	{
		auto [result, skip] = CallPluginsBefore<int>(HookedCall::IEngine__GuidedHit, inspect, missile, damageList);
		if (skip)
			return result;

		TRY_HOOK
		{
			SetTarget(inspect);
			if (const ClientId client = damagedClientId)
			{
				uint inflictorShip = 0;
				memcpy(&inflictorShip, missile + 4, 4);
				const auto clientInflictor = Hk::Client::GetClientIdByShip(inflictorShip);
				if (clientInflictor.has_error())
					return 0; // an NPC has hit them

				if (!AllowPlayerDamage(clientInflictor.value(), client))
					return 1;

				if (FLHookConfig::Get()->general.changeCruiseDisruptorBehaviour &&
				    ((damageList->get_cause() == DamageCause::CruiseDisrupter || damageList->get_cause() == DamageCause::UnkDisrupter) &&
				        !ClientInfo[client].isCruiseActive))
				{
					damageList->set_cause(DamageCause::DummyDisrupter); // so that the game does not take it for a disruptor
				}
			}
		}
		CATCH_HOOK({})

		return 0;
	}

	FARPROC originalGuidedHit;

	/** @brief Replaces the function for hits by missiles, torpedoes and mines. */
	int __fastcall GuidedHit(char* inspect, void*, char* missile, DamageList* damage)
	{
		if (CheckGuidedHit(inspect, missile, damage) == 1)
			return 1;
		return CallMember<int>(originalGuidedHit, inspect, missile, damage);
	}

	/** @brief Replaces the function that adds the damage of one part of a ship to a list. */
	void __fastcall AddDamageEntry(DamageList* damageList, void*, unsigned short subObjectId, float hitPoints, enum DamageEntry::SubObjFate fate)
	{
		if (CallPluginsBefore(HookedCall::IEngine__AddDamageEntry, damageList, subObjectId, hitPoints, fate))
			return;

		// A disruptor that GuidedHit has changed
		if (damageList->get_cause() == DamageCause::DummyDisrupter)
		{
			// Nobody can be hurt while they dock, for example
			bool unknown1 = false;
			bool unknown2 = false;
			float unknown = 0;
			pub::SpaceObj::GetInvincible(ClientInfo[damagedClientId].ship, unknown1, unknown2, unknown);
			if (unknown1 && unknown2)
				return;
		}

		if (nonGunHitsBase && (damageList->get_cause() == DamageCause::CruiseDisrupter))
		{
			const float damage = lastHitPoints - hitPoints;
			hitPoints = lastHitPoints - damage * FLHookConfig::Get()->general.torpMissileBaseDamageMultiplier;
			hitPoints = std::max<float>(hitPoints, 0);
		}

		bool allowDamage = true; // NPCs always do
		if (damageList->is_inflictor_a_player() && damagedClientId)
		{
			const auto attacker = Hk::Client::GetClientIdByShip(damageList->get_inflictor_id());
			allowDamage = attacker.has_value() && AllowPlayerDamage(attacker.value(), damagedClientId);
		}

		if (allowDamage)
			damageList->add_damage_entry(subObjectId, hitPoints, fate);

		TRY_HOOK
		{
			// A base is destroyed when nothing is left of its hull
			if (hitPoints == 0 && subObjectId == 1)
			{
				uint type = 0;
				pub::SpaceObj::GetType(damagedSpaceId, type);
				if (type & (OBJ_DOCKING_RING | OBJ_STATION | OBJ_WEAPONS_PLATFORM))
					BaseDestroyed(damagedSpaceId, Hk::Client::GetClientIdByShip(damageList->get_inflictor_id()).value_or(0));
			}

			if (damagedClientId && subObjectId == 1) // 1 is the hull
			{
				ClientInfo[damagedClientId].lastDamage = *damageList;
			}
		}
		CATCH_HOOK({})

		CallPluginsAfter(HookedCall::IEngine__AddDamageEntry, damageList, subObjectId, hitPoints, fate);

		damagedClientId = 0;
		damagedSpaceId = 0;
	}

	/**
	 * @brief Tells the plugins that something is about to be damaged, and stores what it is.
	 * @param inspect The object that is hit.
	 */
	static void BeforeDamage(char* inspect)
	{
		CallPluginsBefore(HookedCall::IEngine__DamageHit, inspect);

		TRY_HOOK
		{
			SetTarget(inspect);
		}
		CATCH_HOOK({})
	}

	FARPROC originalDamageHit;
	FARPROC originalDamageHit2;

	/** @brief Replaces the function that damages the hull of something. */
	int __fastcall DamageHit(char* inspect, void*, uint hitPoints, DamageList* damage)
	{
		BeforeDamage(inspect);
		return CallMember<int>(originalDamageHit, inspect, hitPoints, damage);
	}

	/** @brief Replaces the function that damages a piece of equipment. */
	int __fastcall DamageHit2(char* inspect, void*, void* equipment, uint hitPoints, DamageList* damage)
	{
		BeforeDamage(inspect);
		return CallMember<int>(originalDamageHit2, inspect, equipment, hitPoints, damage);
	}

	FARPROC originalNonGunWeaponHitsBase;

	/** @brief Replaces the function for hits by missiles, torpedoes and mines on a base. */
	int __fastcall NonGunWeaponHitsBase(char* inspect, void*, char* missile, DamageList* damage)
	{
		lastHitPoints = GetObjectOf(inspect)->get_hit_pts();

		nonGunHitsBase = true;
		const int result = CallMember<int>(originalNonGunWeaponHitsBase, inspect, missile, damage);
		nonGunHitsBase = false;
		return result;
	}
} // namespace IEngineHook
