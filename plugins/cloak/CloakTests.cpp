#include "Test.hpp"

constexpr ushort ACTIVATE_EQUIP = 0x108;
constexpr ushort CREATE_SHIP = 0x204;

constexpr auto SETTINGS = R"({"devices": [{"item": "commodity_gold", "fuel": "commodity_h_fuel", "fuelSeconds": 10, "cooldown": 3}]})";
const Vector NEAR_THE_CENTER = {300, 0, 0};
const Matrix NO_ROTATION = EulerMatrix({0, 0, 0});

/**
 * @brief Finds something that a player has mounted.
 * @param player The player.
 * @param item The nickname of the item.
 * @return The ID of the item in the ship, or 0 if there is none.
 */
static ushort FindMounted(const Player& player, const char* item)
{
	for (const auto& mounted : Players[player.client].equipDescList.equip)
	{
		if (mounted.bMounted && mounted.iArchId == CreateID(item))
			return mounted.sId;
	}
	return 0;
}

/**
 * @brief Finds how much of the ship of a player is cloaked.
 * @param player The player.
 * @return The share, from 0 to 1.
 */
static float GetCloaked(const Player& player)
{
	auto* ship = FindShip(GetShip(player));
	REQUIRE(ship);
	return ship->get_cloak_percentage();
}

/**
 * @brief Lets a player fly to another place, and stay there.
 * @param player The player.
 * @param position The place.
 */
static void FlyTo(const Player& player, const Vector& position)
{
	for (int i = 0; i < 2; i++) // after one message, the server thinks that the ship flies on at the speed it came with
	{
		player.SendPosition(position, NO_ROTATION);
		Wait(1);
	}
}

/**
 * @brief Finds what a player got to know about the equipment of a ship since the last time.
 * @param player The player.
 * @param ship The ship.
 * @param equipment The ID of the piece of equipment in the ship.
 * @return 1 for each time when it was switched on, 0 for each time when it was switched off, and -1 when the ship came into view.
 */
static std::vector<int> TakeSwitches(const Player& player, uint ship, ushort equipment)
{
	std::vector<int> switches;
	std::string wanted(reinterpret_cast<const char*>(&ship), sizeof(ship));
	for (const auto& packet : FakeNetwork::TakePackets(player.client))
	{
		const std::string_view data(reinterpret_cast<const char*>(packet.data()), packet.size());
		const auto type = *reinterpret_cast<const ushort*>(packet.data());
		const auto at = data.find(wanted);
		if (at == std::string_view::npos)
			continue;
		if (type == CREATE_SHIP)
			switches.push_back(-1);
		else if (type == ACTIVATE_EQUIP && *reinterpret_cast<const ushort*>(data.data() + at + sizeof(ship)) == equipment)
			switches.push_back(data[at + sizeof(ship) + sizeof(ushort)]);
	}
	return switches;
}

TEST_CASE("Cloak: ships are invisible as long as the player wants and there is fuel")
{
	const LoadedPlugin plugin("cloak", SETTINGS);
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/cloak") == Lines {L"You have to be in space to cloak."});
	RunAsAdmin(L"addcargo Anna commodity_gold 1");
	RunAsAdmin(L"addcargo Anna commodity_h_fuel 2");
	anna.Launch();
	const ushort cloak = FindMounted(anna, "cloak_fighter");
	REQUIRE(cloak);

	const Player bob(L"Bob");
	bob.Launch();
	Wait(1);
	FakeNetwork::TakePackets(anna.client);
	anna.SendPosition();
	CHECK(TakeSwitches(anna, GetShip(anna), cloak) == std::vector {0}); // otherwise the game would show the ship as cloaked
	CHECK(TakeSwitches(bob, GetShip(anna), cloak) == std::vector {-1, 0});
	CHECK(GetCloaked(anna) == 0);

	CHECK(anna.Say(L"/cloak") == Lines {L"Your ship cloaks."});
	Wait(2);
	CHECK(TakeSwitches(bob, GetShip(anna), cloak) == std::vector {1});
	CHECK(GetCloaked(anna) == doctest::Approx(0.5).epsilon(0.1));
	Wait(3);
	CHECK(GetCloaked(anna) == 1);
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_h_fuel")) == 1);

	SUBCASE("the player wants to be visible again")
	{
		CHECK(anna.Say(L"/cloak") == Lines {L"Your ship becomes visible."});
		Wait(1);
		CHECK(TakeSwitches(anna, GetShip(anna), cloak) == std::vector {0});
		CHECK(anna.Say(L"/cloak") == Lines {L"Your ship is not completely visible yet."});
		Wait(4);
		CHECK(GetCloaked(anna) == 0);
		CHECK(TakeSwitches(bob, GetShip(anna), cloak) == std::vector {0});
		CHECK(anna.Say(L"/cloak").front().starts_with(L"Your cloaking device is ready again in "));
		Wait(3);
		CHECK(anna.Say(L"/cloak") == Lines {L"Your ship cloaks."});
	}
	SUBCASE("there is no fuel left")
	{
		Wait(10);
		CHECK(anna.Read().empty());
		CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_h_fuel")) == 0);
		Wait(6);
		CHECK(anna.Read() == Lines {L"Your cloaking device has no fuel left."});
		Wait(8);
		CHECK(GetCloaked(anna) == 0);
		CHECK(anna.Say(L"/cloak") == Lines {L"You need H-Fuel to cloak."});
	}
	SUBCASE("the player loses the item")
	{
		Hk::Player::TakeCargo(anna.client, CreateID("commodity_gold"), 1);
		Wait(1);
		CHECK(anna.Read() == Lines {L"You need Gold to cloak."});
	}
	SUBCASE("the settings are read again")
	{
		plugin.ChangeSettings(R"({"devices": []})");
		Wait(5);
		CHECK(GetCloaked(anna) == 0);
		CHECK(anna.Say(L"/cloak") == Lines {L"Your ship can't cloak."});
	}
	SUBCASE("the player docks")
	{
		RunAsAdmin(L"beam Anna li01_01_base");
		anna.Land("li01_01_base");
		CHECK_FALSE(FindMounted(anna, "cloak_fighter"));
		CHECK(Hk::Player::SaveChar(PlayerRef(anna.client)).has_value());
		anna.Launch();
		CHECK(FindMounted(anna, "cloak_fighter"));
		CHECK(anna.Say(L"/cloak") == Lines {L"Your ship cloaks."});
	}
}

TEST_CASE("Cloak: only some players and ships can use a cloaking device")
{
	const LoadedPlugin plugin("cloak", R"({"devices": [{"item": "commodity_gold"}, {"item": "", "ships": ["li_elite"]}]})");
	const Player anna(L"Anna");
	anna.Launch();
	CHECK_FALSE(FindMounted(anna, "cloak_fighter"));
	CHECK(anna.Say(L"/cloak") == Lines {L"Your ship can't cloak."});
	RunAsAdmin(L"addcargo Anna commodity_gold 1");
	CHECK(anna.Say(L"/cloak") == Lines {L"Your cloaking device works after you have undocked the next time."});

	const Player bob(L"Bob");
	uint id = 0;
	EquipDescVector loadout;
	REQUIRE(pub::GetLoadoutID(id, "li_elite_loadout") == 0);
	REQUIRE(pub::GetLoadout(loadout, id) == 0);
	REQUIRE(Hk::Player::SetShip(bob.client, CreateID("li_elite"), loadout).has_value());
	bob.Launch();
	CHECK(bob.Say(L"/cloak") == Lines {L"Your ship cloaks."});
}

TEST_CASE("Cloak: a mounted cloaking device belongs to the player")
{
	const LoadedPlugin plugin("cloak");
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna cloak_fighter 1");
	anna.Launch();
	CHECK(anna.Say(L"/cloak") == Lines {L"Your ship can't cloak."}); // it is only in the cargo hold
	RunAsAdmin(L"beam Anna li01_01_base");
	anna.Land("li01_01_base");

	REQUIRE(Hk::Player::AddEquip(anna.client, CreateID("cloak_fighter"), "HpCloak01").has_value());
	const auto cloak = FindMounted(anna, "cloak_fighter");
	anna.Launch();
	Wait(5);
	CHECK(anna.Say(L"/cloak") == Lines {L"Your ship cloaks."});
	RunAsAdmin(L"beam Anna li01_01_base");
	anna.Land("li01_01_base");
	CHECK(FindMounted(anna, "cloak_fighter") == cloak);
}

TEST_CASE("Cloak: there are places where ships have to be visible")
{
	const LoadedPlugin plugin("cloak", R"({"devices": [{"item": ""}], "holeDistance": 0, "blockedAreas": [
		{"object": "li01_02", "radius": 3000}, {"system": "li01", "position": {"x": 0, "y": 8000, "z": 0}, "radius": 500}, {"system": "li02", "position": {"x": 0, "y": 0, "z": 0}}]})");
	const Player anna(L"Anna");
	anna.Launch();
	(void)anna.Read(); // the server puts the ship in front of the base

	const auto isBlocked = [&anna](const Vector& place) {
		FlyTo(anna, place);
		auto answer = anna.Say(L"/cloak");
		if (answer == Lines {L"Your ship cloaks."})
		{
			anna.Say(L"/cloak");
			Wait(20); // until it can cloak again
			return Lines {};
		}
		return answer;
	};
	CHECK(isBlocked({0, 0, 18500}) == Lines {L"Cloaking devices don't work near jump gates and jump holes."});
	CHECK(isBlocked({0, 0, 17500}).empty());
	CHECK(isBlocked({0, 0, -19900}).empty()); // the jump hole
	CHECK(isBlocked({20000, 0, 2900}) == Lines {L"Cloaking devices don't work here."});
	CHECK(isBlocked({0, 8400, 0}) == Lines {L"Cloaking devices don't work here."});
	CHECK(isBlocked(NEAR_THE_CENTER).empty());

	CHECK(anna.Say(L"/cloak") == Lines {L"Your ship cloaks."});
	Wait(5);
	FlyTo(anna, {0, 0, 19000});
	CHECK(anna.Read() == Lines {L"Cloaking devices don't work near jump gates and jump holes."});
	Wait(5);
	CHECK(GetCloaked(anna) == 0);
}

TEST_CASE("Cloak: ships become visible when they dock")
{
	const LoadedPlugin plugin("cloak", R"({"devices": [{"item": "", "cooldown": 0}]})");
	const Player anna(L"Anna");
	anna.Launch();
	anna.Say(L"/cloak");
	Wait(5);
	anna.AskToDock("li01_02"); // it is far away
	Wait(1);
	CHECK(anna.Read() == Lines {L"You can't be cloaked when you dock."});
	Wait(5);
	CHECK(GetCloaked(anna) == 0);
	CHECK(anna.Say(L"/cloak") == Lines {L"You can't be cloaked when you dock."});
	anna.CancelDocking();
	CHECK(anna.Say(L"/cloak") == Lines {L"Your ship cloaks."});
}

TEST_CASE("Cloak: ships can cloak again after a trade lane")
{
	const LoadedPlugin plugin("cloak", R"({"devices": [{"item": "", "cooldown": 0}]})");
	const Player anna(L"Anna");
	anna.Launch();
	RunAsAdmin(L"beam Anna li03_01_base"); // there is a trade lane
	anna.Land("li03_01_base");
	anna.Launch();
	const uint ship = GetShip(anna);
	const uint entrance = CreateID("li03_lane_1");
	const uint exit = CreateID("li03_lane_2");
	FlyTo(anna, {35000, 0, 0});
	CallPluginsAfter(HookedCall::IEngine__DockCall, ship, entrance, 0, PROCEED_DOCK);
	GetServer().GoTradelane(anna.client, {ship, entrance, exit});
	CHECK(anna.Say(L"/cloak").size() == 1);
	GetServer().StopTradelane(anna.client, ship, entrance, exit);
	CHECK(anna.Say(L"/cloak") == Lines {L"Your ship cloaks."});
}

TEST_CASE("Cloak: the shield is off as long as the ship is cloaked")
{
	const LoadedPlugin plugin("cloak", R"({"devices": [{"item": ""}]})");
	const Player anna(L"Anna");
	uint id = 0;
	EquipDescVector loadout;
	REQUIRE(pub::GetLoadoutID(id, "li_freighter_loadout") == 0);
	REQUIRE(pub::GetLoadout(loadout, id) == 0);
	REQUIRE(Hk::Player::SetShip(anna.client, CreateID("li_freighter"), loadout).has_value());
	anna.Launch();

	const auto isShieldOn = [&anna] {
		return GetEquipment(*FindShip(GetShip(anna))).FindFirst(CEquip::Shield)->IsActive();
	};
	CHECK(isShieldOn());
	anna.Say(L"/cloak");
	CHECK_FALSE(isShieldOn());
	Wait(5);
	anna.Say(L"/cloak");
	Wait(3);
	CHECK_FALSE(isShieldOn());
	Wait(3);
	CHECK(isShieldOn());
}

TEST_CASE("Cloak: the item can be a weapon that needs energy")
{
	const LoadedPlugin plugin(
	    "cloak", R"({"devices": [{"item": "li_gun01_mark01", "usesEnergy": true, "cooldown": 0, "cloakFuse": "a_fuse_that_does_not_exist"}]})");
	const Player anna(L"Anna");
	REQUIRE(Hk::Player::AddEquip(anna.client, CreateID("li_gun01_mark01"), "HpWeapon01").has_value());
	const std::string groups = "wg = 0, HpWeapon02\nwg = 1, HpWeapon01\n";
	Players[anna.client].weaponGroup.value = groups.c_str();
	anna.Launch();

	const auto& weaponGroups = Players[anna.client].weaponGroup.value;
	const auto isPowerOn = [&anna] {
		return GetEquipment(*FindShip(GetShip(anna))).FindFirst(CEquip::Power)->IsActive();
	};
	GetServer().ActivateEquip(anna.client, {GetShip(anna), FindMounted(anna, "li_gun01_mark01"), true});
	CHECK(anna.Read() == Lines {L"Your ship cloaks."});
	CHECK(std::string_view(weaponGroups.c_str()).starts_with("wg = 0, HpWeapon02\nwg = 0, HpWeapon01\nwg = 1, HpWeapon01\n"));
	CHECK_FALSE(isPowerOn());

	Wait(5);
	REQUIRE(GetCloaked(anna) == 1);
	const float energy = FindShip(GetShip(anna))->get_power();
	Wait(2);
	CHECK(FindShip(GetShip(anna))->get_power() < energy); // because the weapon is fired
	FindShip(GetShip(anna))->set_power(50);
	Wait(1);
	CHECK(anna.Read() == Lines {L"Your ship has no energy left for the cloaking device."});
	CHECK(isPowerOn());
	CHECK(std::string_view(weaponGroups.c_str()) == "wg = 0, HpWeapon02\n");

	// If the ship is destroyed while it is cloaked, the next one must not cloak as soon as the player chooses a group of weapons
	Wait(5);
	anna.Say(L"/cloak");
	REQUIRE(std::string_view(weaponGroups.c_str()).find("HpWeapon01") != std::string_view::npos);
	DestroyShip(anna, DamageCause::Gun);
	anna.GoToCharacterList();
	anna.Select(L"Anna");
	anna.Launch();
	anna.SendPosition();
	CHECK(std::string_view(Players[anna.client].weaponGroup.value.c_str()) == "wg = 0, HpWeapon02\n");
}

TEST_CASE("Cloak: missiles don't find ships that are cloaked")
{
	const LoadedPlugin plugin("cloak", R"({"devices": [{"item": ""}]})");
	const Player anna(L"Anna");
	anna.Launch();
	const Player bob(L"Bob");
	bob.Launch();
	Wait(1);

	struct Missile // what the server knows when it creates one
	{
		uint unknown = 0;
		uint owner = 0;
		uint weapon = 0;
		const Archetype::Equipment* archetype = nullptr;
		Vector position {};
		Matrix rotation = EulerMatrix({0, 0, 0});
		Vector speed {};
		uint target = 0;
		uint part = 0;
	};
	static_assert(offsetof(Missile, target) == 0x4C);

	// Bob fires at Anna. The server calls the function at this place when somebody has fired a missile.
	const auto fire = [&anna, &bob] {
		uint ship = GetShip(bob);
		IObjInspectImpl* inspect = nullptr;
		uint system = 0;
		REQUIRE(GetShipInspect(ship, inspect, system));

		Missile missile;
		missile.owner = ship;
		missile.archetype = Archetype::GetEquipment(CreateID("missile_ammo"));
		REQUIRE(missile.archetype);
		missile.target = GetShip(anna);
		const char* call = SRV_ADDR(0xE1AE);
		int distance = 0;
		memcpy(&distance, call + 1, sizeof(distance));
		CallMember<void>(call + 5 + distance, reinterpret_cast<const void*>(system), &missile);
		return missile.target;
	};
	CHECK(fire() == GetShip(anna));
	anna.Say(L"/cloak");
	Wait(5);
	CHECK(fire() == 0);
}
