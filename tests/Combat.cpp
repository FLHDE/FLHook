#include "Test.hpp"

#include "Hooks/Engine/Engine.hpp"

// These call the functions of the server that damage a ship, as if somebody had hit it. FLHook replaces them in the tables of functions.
constexpr DWORD HULL_WAS_HIT = 0x872CC;
constexpr DWORD EQUIPMENT_WAS_HIT = 0x87330;
constexpr ushort HULL = 1;
constexpr uint ANY_EQUIPMENT = 0xFFFFFFFF;

static IObjInspectImpl* GetShipOf(const Player& player)
{
	IObjInspectImpl* ship = nullptr;
	uint unknown = 0;
	REQUIRE(GetShipInspect(Players[player.client].shipId, ship, unknown));
	return ship;
}

//! Returns what the server has written down about the hit
template<typename... Arguments>
static DamageList Hit(const Player& attacker, const Player& target, DWORD function, Arguments... arguments)
{
	DamageList damage;
	damage.set_inflictor_owner_player(attacker.client);
	damage.set_inflictor_id(Players[attacker.client].shipId);
	damage.set_cause(DamageCause::Gun);

	const auto* ship = GetShipOf(target);
	const char* table = *reinterpret_cast<const char* const*>(ship);
	CallVirtual<int>(SRV_ADDR(function) - table, ship, arguments..., &damage);
	return damage;
}

TEST_CASE("Players can damage each other, but not right after they have launched")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	CHECK(Hit(bob, anna, HULL_WAS_HIT, 10.0f).damageEntries.size() == 0);

	Wait(60);
	CHECK(Hit(bob, anna, HULL_WAS_HIT, 10.0f).get_hit_pts_left(HULL) == 990.0f);

	auto* equipment = GetEquipManager(reinterpret_cast<CEqObj*>(IEngineHook::GetObjectOf(GetShipOf(anna))))->FindFirst(ANY_EQUIPMENT);
	REQUIRE(equipment);
	CHECK(Hit(bob, anna, EQUIPMENT_WAS_HIT, equipment, 1.0f).damageEntries.size() == 1);
}

TEST_CASE("Everyone is told who was killed")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	(void)bob.Read();

	RunAsAdmin(L"kill Anna");
	CHECK(anna.Read() == Lines {L"Death: Anna was killed by an admin"});
	CHECK(bob.Read() == Lines {L"Death: Anna was killed by an admin"});
	CHECK(ClientInfo[anna.client].ship == 0);
}
