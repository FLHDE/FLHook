#include "Test.hpp"

#include "Hooks/Engine/Engine.hpp"

TEST_CASE("Players can damage each other, but not right after they have launched")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	CHECK(bob.Shoot(GetShip(anna), 10).damageEntries.size() == 0);

	Wait(60);
	constexpr ushort HULL = 1;
	CHECK(bob.Shoot(GetShip(anna), 10).get_hit_pts_left(HULL) == 990.0f);

	constexpr DWORD EQUIPMENT_WAS_HIT = 0x87330;
	constexpr uint ANY_EQUIPMENT = 0xFFFFFFFF;
	auto* ship = GetInspect(GetShip(anna));
	auto* equipment = GetEquipManager(reinterpret_cast<CEqObj*>(IEngineHook::GetObjectOf(ship)))->FindFirst(ANY_EQUIPMENT);
	REQUIRE(equipment);
	DamageList damage;
	damage.set_inflictor_owner_player(bob.client);
	damage.set_inflictor_id(GetShip(bob));
	damage.set_cause(DamageCause::Gun);
	CallInTable(EQUIPMENT_WAS_HIT, ship, equipment, 1.0f, &damage);
	CHECK(damage.damageEntries.size() == 1);
}

TEST_CASE("Everyone is told which player has killed another one")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	Wait(60);
	(void)bob.Read();

	bob.Shoot(GetShip(anna), 1000);
	CHECK(bob.Read() == Lines {L"Death: Anna was killed by Bob (Gun)"});
	CHECK(ClientInfo[anna.client].ship == 0);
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

TEST_CASE("Everyone is told about deaths that nobody has caused")
{
	const Player anna(L"Anna");
	const auto die = [&](DamageCause cause) {
		anna.Launch();
		(void)anna.Read();
		DestroyShip(anna, cause);
		CHECK(ClientInfo[anna.client].ship == 0);
		const auto lines = anna.Read();
		anna.GoToCharacterList();
		anna.Select(L"Anna");
		return lines;
	};

	CHECK(die(DamageCause::Collision) == Lines {L"Death: Anna has died"});
	CHECK(die(DamageCause::Unknown) == Lines {L"Death: Anna has died"});
	CHECK(die(DamageCause::Suicide) == Lines {L"Death: Anna committed suicide"});
}

TEST_CASE("A fuse burns for as long as the files of the game say")
{
	const Player anna(L"Anna");
	anna.Launch();
	const uint ship = GetShip(anna);
	auto* object = reinterpret_cast<IObjRW*>(GetInspect(ship));
	CHECK_FALSE(Hk::Admin::LightFuse(object, CreateID("nothing")));

	CHECK(Hk::Admin::LightFuse(object, CreateID("slow_death")));
	Wait(1);
	CHECK(GetHull(ship) > 0);
	Wait(2);
	CHECK(ClientInfo[anna.client].ship == 0);
}

TEST_CASE("A ship belongs to nobody if there is none")
{
	const Player anna(L"Anna"); // is on a base
	CHECK(Hk::Client::GetClientIdByShip(0).has_error());

	anna.Launch();
	CHECK(Hk::Client::GetClientIdByShip(GetShip(anna)).value() == anna.client);
}

TEST_CASE("A ship that was destroyed is nowhere")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	CHECK(Hk::Solar::GetLocation(anna.client, IdType::Client).error() == Error::PlayerNotInSpace);

	anna.Launch();
	bob.Launch();
	Wait(60);
	const uint ship = GetShip(anna);
	CHECK(Hk::Solar::GetLocation(ship, IdType::Ship).value().first.x == Hk::Solar::GetLocation(anna.client, IdType::Client).value().first.x);
	bob.Shoot(ship, 1000);
	Wait(5);
	CHECK(Hk::Solar::GetLocation(ship, IdType::Ship).error() == Error::InvalidSpaceObjId);
	CHECK(Hk::Solar::GetLocation(ship, IdType::Equip).error() == Error::InvalidIdType);
}

TEST_CASE("A player who is not in space has no ship")
{
	const Player anna(L"Anna");
	Player bob(L"Bob");
	anna.Launch();
	const auto launch = [&] {
		bob.Launch();
		anna.Target(GetShip(bob));
		CHECK(Hk::Player::GetTargetClientID(anna.client).value() == bob.client);
	};
	const auto isGone = [&] {
		return ClientInfo[bob.client].ship == 0 && Hk::Player::GetTargetClientID(anna.client).has_error();
	};

	launch();
	(void)RunAsAdmin(L"beam Bob li01_01_base");
	bob.Land("li01_01_base");
	CHECK(isGone());

	launch();
	bob.GoToCharacterList();
	Wait(1); // the server takes the ship out of space
	CHECK(isGone());
	bob.Select(L"Bob");

	// Commands for the player who is targeted must not find somebody without a name
	launch();
	bob.Leave();
	CHECK(isGone());
	bob.ComeBack();
	bob.Select(L"Bob");
}
