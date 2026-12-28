#include "Test.hpp"

constexpr auto SETTINGS = R"({"ships": [{"ship": "li_freighter", "slots": 1, "interior": "li03_01_base", "dockPosition": {"x": 0, "y": -50, "z": 0}}]})";

/**
 * @brief Gives a player another ship.
 * @param player The player, who has to be on a base.
 * @param ship The nickname of the ship.
 */
static void SetShip(const Player& player, const std::string& ship)
{
	uint id = 0;
	EquipDescVector loadout;
	REQUIRE(pub::GetLoadoutID(id, (ship + "_loadout").c_str()) == 0);
	REQUIRE(pub::GetLoadout(loadout, id) == 0);
	REQUIRE(Hk::Player::SetShip(player.client, CreateID(ship.c_str()), loadout).has_value());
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
		player.SendPosition(position, EulerMatrix({0, 0, 0}));
		Wait(1);
	}
}

/**
 * @brief Lets a player use a jump gate.
 * @param player The player.
 * @param gate The nickname of the jump gate.
 */
static void StartJump(const Player& player, const char* gate)
{
	const uint ship = GetShip(player);
	const uint target = CreateID(gate);
	CallPluginsAfter(HookedCall::IEngine__DockCall, std::as_const(ship), std::as_const(target), 0, PROCEED_DOCK);
	REQUIRE(Hk::Player::InstantDock(player.client, target).has_value());
}

/**
 * @brief Does what the game of a player does while the ship jumps.
 * @param player The player.
 */
static void FinishJump(const Player& player)
{
	GetServer().SystemSwitchOutComplete(GetShip(player), player.client);
	GetServer().JumpInComplete(Players[player.client].systemId, GetShip(player));
}

/**
 * @brief Checks whether a player is near a place in space.
 * @param player The player.
 * @param system The nickname of the system.
 * @param position The place.
 * @return True if that is the case.
 */
static bool IsAt(const Player& player, const char* system, const Vector& position)
{
	const auto location = Hk::Solar::GetLocation(GetShip(player), IdType::Ship);
	return Players[player.client].systemId == CreateID(system) && location.has_value() && Hk::Math::Distance3D(location.value().first, position) < 1;
}

/**
 * @brief Checks whether a player is on a base.
 * @param player The player.
 * @param base The nickname of the base.
 * @return True if that is the case.
 */
static bool IsOn(const Player& player, const char* base)
{
	return Players[player.client].baseId == CreateID(base);
}

/**
 * @brief Lets a player leave the group.
 * @param player The player.
 */
static void LeaveGroup(const Player& player)
{
	REQUIRE(CPlayerGroup::FromGroupID(Players.GetGroupID(player.client))->DelMember(player.client));
}

/**
 * @brief Lets a player arrive on board, after the server has moved them there from space in the same system.
 * @param player The player.
 */
static void LandInInterior(const Player& player)
{
	Wait(1);
	REQUIRE(Players[player.client].shipId == 0); // the server has taken the ship out of space
	player.Land("li03_01_base");
}

/** @brief Two players in a group. The ship of Bob can take Anna on board, whose ship is next to it. */
struct Group final
{
	LoadedPlugin plugin {"carrier", SETTINGS};
	Player bob {L"Bob"};
	Player anna {L"Anna"};

	/** @brief Lets both undock. */
	Group()
	{
		SetShip(bob, "li_freighter");
		bob.Launch();
		anna.Launch();
		(void)anna.Read();
		(void)bob.Read();
		anna.JoinGroup(bob);
		FlyTo(bob, {1000, 0, 0});
		FlyTo(anna, {1000, -20, 0});
		anna.Target(bob);
	}

	/** @brief Lets Anna dock at the ship of Bob. */
	void Dock() const
	{
		REQUIRE(anna.Say(L"/dock") == Lines {L"You are on board of the ship of Bob. Undock to leave it."});
		anna.Land("li03_01_base");
		REQUIRE(IsOn(anna, "li03_01_base"));
	}
};

TEST_CASE("Carrier: players can dock at a ship, and leave it where it is then")
{
	const Group group;
	const auto& [plugin, bob, anna] = group;
	(void)bob.Read();
	group.Dock();
	CHECK(bob.Read() == Lines {L"Anna is on board of your ship."});

	FlyTo(bob, {5000, 0, 0});
	anna.Launch();
	CHECK(Players[anna.client].systemId == CreateID("li03"));
	FinishJump(anna);
	CHECK(IsAt(anna, "li01", {5000, -50, 0}));
	CHECK(bob.Read() == Lines {L"Anna has left your ship."});

	SUBCASE("whoever dies is on board again")
	{
		DestroyShip(anna, DamageCause::Gun);
		anna.GoToCharacterList();
		anna.Select(L"Anna");
		CHECK(IsOn(anna, "li03_01_base"));
		FlyTo(bob, {7000, 0, 0});
		anna.Launch();
		FinishJump(anna);
		CHECK(IsAt(anna, "li01", {7000, -50, 0}));
	}
	SUBCASE("this is not so if they have left the group")
	{
		LeaveGroup(anna);
		(void)anna.Read();
		Wait(1);
		CHECK(anna.Read() == Lines {L"You are not in the group of Bob any more, so you don't come back to the ship of Bob when you die."});
		DestroyShip(anna, DamageCause::Gun);
		anna.GoToCharacterList();
		anna.Select(L"Anna");
		anna.Launch();
		FinishJump(anna);
		CHECK(IsAt(anna, "li01", {1000, -20, 0})); // where they have docked
	}
	SUBCASE("this is not so if they have docked somewhere else")
	{
		RunAsAdmin(L"beam Anna li03_01_base");
		anna.Land("li03_01_base");
		RunAsAdmin(L"beam Anna li01_01_base");
		anna.Launch();
		RunAsAdmin(L"beam Anna li01_01_base");
		anna.Land("li01_01_base");
		RunAsAdmin(L"beam Anna li03_01_base");
		anna.Launch();
		RunAsAdmin(L"beam Anna li03_01_base");
		anna.Land("li03_01_base");
		anna.Launch();
		CHECK(IsAt(anna, "li03", {10000, 0, -50}));
	}
}

TEST_CASE("Carrier: passengers follow the ship to its base, or to where it was last")
{
	Group group;
	auto& [plugin, bob, anna] = group;
	group.Dock();

	SUBCASE("the ship is on a base")
	{
		RunAsAdmin(L"beam Bob li01_02_base");
		bob.Land("li01_02_base");
		anna.Launch();
		CHECK(IsOn(anna, "li01_02_base"));
		anna.Land("li01_02_base");

		// They have nothing to do with the ship any more
		bob.Launch();
		anna.Launch();
		CHECK(IsAt(anna, "li01", {20000, 0, -50}));
	}
	SUBCASE("the ship is on the base that is also its interior")
	{
		RunAsAdmin(L"beam Bob li03_01_base");
		bob.Land("li03_01_base");
		anna.Launch();
		CHECK(IsAt(anna, "li03", {10000, 0, -50}));
		bob.Launch();
		RunAsAdmin(L"beam Anna li03_01_base");
		anna.Land("li03_01_base");
		anna.Launch();
		CHECK(IsAt(anna, "li03", {10000, 0, -50})); // they have nothing to do with the ship any more
	}
	SUBCASE("the player with the ship has left")
	{
		bob.Leave();
		anna.Launch();
		FinishJump(anna);
		CHECK(IsAt(anna, "li01", {1000, -20, 0}));
	}
	SUBCASE("the player with the ship was deleted, and somebody else has got the name")
	{
		bob.Leave();
		RunAsAdmin(L"deletechar Bob");
		const Player other(L"Bob");
		SetShip(other, "li_freighter");
		RunAsAdmin(L"unloadplugin carrier"); // like a restart of the server
		RunAsAdmin(L"loadplugin carrier");
		other.Launch();
		anna.Launch();
		FinishJump(anna);
		CHECK(IsAt(anna, "li01", {1000, -20, 0})); // where they have docked at the old ship
	}
	SUBCASE("the player with the ship has left after they were on a base")
	{
		RunAsAdmin(L"beam Bob li01_02_base");
		bob.Land("li01_02_base");
		bob.Leave();
		anna.Launch();
		CHECK(IsOn(anna, "li01_02_base"));
	}
	SUBCASE("the player with the ship has another ship now")
	{
		RunAsAdmin(L"beam Bob li01_02_base");
		bob.Land("li01_02_base");
		SetShip(bob, "li_elite");
		bob.Launch();
		anna.Launch();
		CHECK(IsOn(anna, "li01_02_base"));
	}
	SUBCASE("the passenger was offline, and the server was restarted")
	{
		anna.Leave();
		RunAsAdmin(L"beam Bob li01_02_base");
		bob.Land("li01_02_base");
		bob.Leave();
		RunAsAdmin(L"unloadplugin carrier");
		RunAsAdmin(L"loadplugin carrier");
		anna.ComeBack();
		anna.Select(L"Anna");
		CHECK(IsOn(anna, "li03_01_base"));
		anna.Launch();
		CHECK(IsOn(anna, "li01_02_base"));
	}
}

TEST_CASE("Carrier: ships can jump while somebody wants to leave them")
{
	Group group;
	auto& [plugin, bob, anna] = group;
	group.Dock();

	SUBCASE("nobody can leave the ship then")
	{
		StartJump(bob, "li01_to_li03");
		anna.Launch();
		CHECK(anna.Read().back() == L"The ship of Bob is about to jump. You can't leave it now.");
		LandInInterior(anna);

		FinishJump(bob);
		FlyTo(bob, {3000, 0, 0});
		anna.Launch();
		CHECK(IsAt(anna, "li03", {3000, -50, 0})); // the interior is in this system
	}
	SUBCASE("the passenger is on the way to it")
	{
		anna.Launch();
		StartJump(bob, "li01_to_li03");
		FinishJump(anna);
		CHECK(Players[anna.client].systemId == CreateID("li01"));
		CHECK_FALSE(IsAt(anna, "li01", {1000, -50, 0}));

		FinishJump(bob);
		FlyTo(bob, {3000, 0, 0});
		FinishJump(anna);
		CHECK(IsAt(anna, "li03", {3000, -50, 0}));
	}
	SUBCASE("the passenger leaves the server on the way")
	{
		anna.Launch();
		anna.Leave();
		anna.ComeBack();
		anna.Select(L"Anna");
		CHECK(Players[anna.client].baseId == 0);
		GetServer().RequestCreateShip(anna.client);
		GetServer().PlayerLaunch(Players[anna.client].iCreatedShipId, anna.client);
		LandInInterior(anna);
	}
}

TEST_CASE("Carrier: there are reasons why somebody can't dock")
{
	Group group;
	auto& [plugin, bob, anna] = group;
	SUBCASE("it is not the ship of a player")
	{
		anna.Target(CreateID("li01_01"));
		CHECK(anna.Say(L"/dock") == Lines {L"Select the ship of a player at which you want to dock."});
	}
	SUBCASE("the other ship is too small")
	{
		bob.Target(anna);
		CHECK(bob.Say(L"/dock") == Lines {L"This ship can't take others on board."});
	}
	SUBCASE("their own ship is too large")
	{
		plugin.ChangeSettings(R"({"ships": [{"ship": "li_freighter", "interior": "li03_01_base"}], "tooLargeShips": ["ge_fighter"]})");
		CHECK(anna.Say(L"/dock") == Lines {L"Your ship is too large to dock there."});
	}
	SUBCASE("it is too far away")
	{
		FlyTo(anna, {1200, 0, 0});
		CHECK(anna.Say(L"/dock") == Lines {L"You have to be closer than 100 metres to dock."});
	}
	SUBCASE("they are not in the group")
	{
		LeaveGroup(anna);
		CHECK(anna.Say(L"/dock").back() == L"You can only dock at ships of your group.");
		plugin.ChangeSettings(R"({"ships": [{"ship": "li_freighter", "interior": "li03_01_base"}], "onlyGroup": false})");
		CHECK(anna.Say(L"/dock") == Lines {L"You are on board of the ship of Bob. Undock to leave it."});
	}
	SUBCASE("there is no room as long as others are on board")
	{
		const Player cleo(L"Cleo");
		cleo.Launch();
		(void)cleo.Read();
		cleo.JoinGroup(bob);
		FlyTo(cleo, {1000, -20, 0});
		cleo.Target(bob);
		group.Dock();
		CHECK(cleo.Say(L"/dock").back() == L"There is no room for another ship.");
		anna.Leave();
		CHECK(cleo.Say(L"/dock").back() == L"You are on board of the ship of Bob. Undock to leave it.");
	}
	SUBCASE("there is no way back from the interior")
	{
		plugin.ChangeSettings(R"({"ships": [{"ship": "li_freighter", "interior": "li02_01_base"}]})");
		CHECK(anna.Say(L"/dock") == Lines {L"You can't dock at ships in this system."});
	}
	SUBCASE("they are on a base")
	{
		RunAsAdmin(L"beam Anna li01_01_base");
		anna.Land("li01_01_base");
		CHECK(anna.Say(L"/dock") == Lines {L"You have to be in space to dock."});
	}
}
