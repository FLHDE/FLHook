#include "Test.hpp"

static const Lines NO_SHIPS = {L"You have no ships in this hangar. Type /hangar store to leave yours here, or /hangar all to see the other bases."};

constexpr const char* WEAPON_GROUPS = "wg = 1, HpWeapon01\n";

/**
 * @brief Gives a player a Defender with a gun, which nobody sells in this world.
 * @param player The player.
 */
static void GiveDefender(const Player& player)
{
	uint id = 0;
	EquipDescVector loadout;
	REQUIRE(pub::GetLoadoutID(id, "li_elite_loadout") == 0);
	REQUIRE(pub::GetLoadout(loadout, id) == 0);
	REQUIRE_FALSE(Hk::Player::SetShip(player.client, CreateID("li_elite"), loadout, WEAPON_GROUPS).has_error());
}

/**
 * @brief Checks whether a player flies a certain ship.
 * @param player The player.
 * @param ship The nickname of the ship.
 * @return True if that is the case.
 */
static bool IsIn(const Player& player, const char* ship)
{
	return Players[player.client].shipArchetype == CreateID(ship);
}

/**
 * @brief Checks whether a player has an item on their ship.
 * @param player The player.
 * @param item The nickname of the item.
 * @return True if that is the case.
 */
static bool Has(const Player& player, const char* item)
{
	const auto& equipment = Players[player.client].equipDescList.equip;
	return std::any_of(equipment.begin(), equipment.end(), [id = CreateID(item)](const EquipDesc& equip) { return equip.iArchId == id; });
}

/**
 * @brief Lets a player leave and come back.
 * @param player The player.
 */
static void Reconnect(Player& player)
{
	player.Leave();
	player.ComeBack();
	player.Select(player.name);
	(void)player.Read();
}

TEST_CASE("Hangar: players can store a ship and get it back")
{
	const LoadedPlugin plugin("hangar", R"({"cost": 100})");
	Player anna(L"Anna");
	CHECK(anna.Say(L"/hangar store") == Lines {L"You can't store this Starflier, because you would only get the same one instead."});
	CHECK(anna.Say(L"/hangar") == NO_SHIPS);

	GiveDefender(anna);
	RunAsAdmin(L"addcargo Anna commodity_gold 3");
	CHECK(anna.Say(L"/hangar store") == Lines {L"Your Defender is in the hangar.", L"You have a Starflier until you get another ship, here or from a dealer."});
	CHECK(IsIn(anna, "ge_fighter"));
	CHECK_FALSE(Has(anna, "commodity_gold"));
	CHECK(Hk::Player::GetCash(anna.client).value() == 900);
	CHECK(anna.Say(L"/hangar") == Lines {L"1 = Defender", L"Type /hangar take and a number to get a ship. Yours stays here then."});
	CHECK(anna.Say(L"/hangar all") == Lines {L"Planet Manhattan: Defender"});

	// The server saves the ship although nobody sells it here, and the player can fly it
	Reconnect(anna);
	CHECK(IsIn(anna, "ge_fighter"));
	CHECK(anna.Say(L"/hangar take 2") == Lines {L"There is no number 2 in the list. Type /hangar to see it."});
	CHECK(anna.Say(L"/hangar take 1") == Lines {L"You have your Defender back."});
	CHECK(Hk::Player::GetCash(anna.client).value() == 900); // the Starflier is not stored
	CHECK(anna.Say(L"/hangar") == NO_SHIPS);

	Reconnect(anna);
	CHECK(IsIn(anna, "li_elite"));
	CHECK(Has(anna, "li_gun01_mark01"));
	CHECK(Has(anna, "commodity_gold"));
	CHECK(std::string(Players[anna.client].weaponGroup.value.c_str()) == WEAPON_GROUPS);
	anna.Launch();
	CHECK(ClientInfo[anna.client].ship != 0);
	CHECK(anna.Say(L"/hangar store") == Lines {L"You have to be docked at a base."});
}

TEST_CASE("Hangar: players leave their ship when they take another one")
{
	const LoadedPlugin plugin("hangar", R"({"cost": 400, "maximumShips": 1})");
	const Player anna(L"Anna");
	GiveDefender(anna);
	anna.Say(L"/hangar store");
	RunAsAdmin(L"addcargo Anna commodity_gold 1"); // so it is no longer the ship that everyone gets
	CHECK(anna.Say(L"/hangar store") == Lines {L"The hangars only have room for 1 of your ships. Type /hangar all to see where they are."});

	CHECK(anna.Say(L"/hangar take 1") == Lines {L"Your Starflier is in the hangar.", L"You have your Defender back."});
	CHECK(Hk::Player::GetCash(anna.client).value() == 200);
	CHECK(anna.Say(L"/hangar take 1") == Lines {L"This costs 400 credits, but you only have 200."});
	CHECK(IsIn(anna, "li_elite"));

	RunAsAdmin(L"setcash Anna 1000");
	anna.Say(L"/hangar take 1");
	CHECK(IsIn(anna, "ge_fighter"));
	CHECK(Has(anna, "commodity_gold"));
}

TEST_CASE("Hangar: damaged ships are not stored")
{
	const LoadedPlugin plugin("hangar", R"({"cost": 0})");
	const Player anna(L"Anna");
	GiveDefender(anna);
	Players[anna.client].fRelativeHealth = 0.5f;
	CHECK(anna.Say(L"/hangar store") == Lines {L"Your ship is damaged. Repair it first."});
	CHECK(IsIn(anna, "li_elite"));

	// The ship from the hangar is not damaged only because the other one was
	Players[anna.client].fRelativeHealth = 1.0f;
	anna.Say(L"/hangar store");
	Players[anna.client].fRelativeHealth = 0.5f;
	CHECK(anna.Say(L"/hangar take 1") == Lines {L"You have your Defender back."});
	CHECK(Players[anna.client].fRelativeHealth == 1.0f);
}

TEST_CASE("Hangar: the ships belong to the account or to the character")
{
	const auto play = [](const Player& player, const std::wstring& character) {
		player.GoToCharacterList();
		player.Select(character);
		(void)player.Read();
	};
	const Lines shared = {L"Planet Manhattan: Defender"};
	const Lines none = {L"You have no ships in the hangars."};

	Player anna(L"Anna");
	anna.GoToCharacterList();
	anna.CreateCharacter(L"Hanna");
	anna.Select(L"Anna");
	{
		const LoadedPlugin plugin("hangar", R"({"cost": 0})");
		GiveDefender(anna);
		anna.Say(L"/hangar store");
		play(anna, L"Hanna");
		CHECK(anna.Say(L"/hangar all") == shared);
	}
	{
		const LoadedPlugin plugin("hangar", R"({"cost": 0, "owner": "Character"})");
		CHECK(anna.Say(L"/hangar all") == none);
		play(anna, L"Anna");
		CHECK(anna.Say(L"/hangar all") == shared);

		// They stay in the hangar when the character is renamed
		REQUIRE_FALSE(Hk::Player::Rename(L"Anna", L"Johanna", false).has_error());
		anna.ComeBack();
		anna.Select(L"Johanna");
		(void)anna.Read();
		CHECK(anna.Say(L"/hangar all") == shared);
	}
}
