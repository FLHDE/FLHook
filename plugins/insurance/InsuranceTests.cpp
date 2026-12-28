#include "Test.hpp"

constexpr auto GUN = "li_gun01_mark01";
constexpr auto NANOBOT = "ge_s_repair_01";

/**
 * @brief Finds what a player has mounted at the place for weapons.
 * @param player The player.
 * @return The item, or null if there is nothing.
 */
static EquipDesc* FindGun(const Player& player)
{
	for (auto& item : Players[player.client].equipDescList.equip)
	{
		if (item.bMounted && std::string_view(item.szHardPoint.value) == "HpWeapon01")
			return &item;
	}
	return nullptr;
}

/**
 * @brief Gives a player a gun, five nanobots and 10,000 credits.
 * @param player The player.
 */
static void Equip(const Player& player)
{
	REQUIRE(Hk::Player::AddEquip(player.client, CreateID(GUN), "HpWeapon01").has_value());
	REQUIRE(Hk::Player::AddCargo(player.client, CreateID(NANOBOT), 5, false).has_value());
	REQUIRE(FindGun(player));
	RunAsAdmin(std::format(L"setcash {} 10000", player.name));
	(void)player.Read();
}

/**
 * @brief Damages the ship of a player, and takes the gun and two nanobots from them.
 * @param player The player, who is in space.
 */
static void LoseEverything(const Player& player)
{
	Players[player.client].fRelativeHealth = 0.5f;
	auto& equipment = Players[player.client].equipDescList.equip;
	for (auto item = equipment.begin(); item != equipment.end(); ++item)
	{
		if (&*item == FindGun(player))
		{
			equipment.erase(item);
			break;
		}
	}
	Players[player.client].lShadowEquipDescList.equip = equipment; // the server does the same, otherwise it takes this for cheating
	Hk::Player::PlayerRecalculateCRC(player.client);
	Hk::Player::TakeCargo(player.client, CreateID(NANOBOT), 2);
	REQUIRE(!FindGun(player));
	REQUIRE(Hk::Player::CountCargo(player.client, CreateID(NANOBOT)) == 3);
}

TEST_CASE("Insurance: players get back what they have lost, and the rest of the deposit")
{
	const LoadedPlugin plugin("insurance");
	const Player anna(L"Anna");
	Equip(anna);
	const uint repair = Hk::Player::GetRepairCost(anna.client, true); // 330 for the hull, and a third of the price of the gun
	const auto gunCost = static_cast<uint>(GoodList_get()->find_by_archetype(CreateID(GUN))->fPrice / 3);
	const uint deposit = repair + 5 * 50;
	CHECK(anna.Say(L"/insurance") ==
	    Lines {L"Your ship, equipment, ammo, nanobots and shield batteries are insured.",
	        std::format(L"The deposit is {} credits when you undock. You get back what is not needed.", ToMoneyStr(deposit))});

	anna.Launch();
	CHECK(anna.Read() == Lines {std::format(L"Your ship is insured. You get the deposit of {} credits back when you dock.", ToMoneyStr(deposit))});
	CHECK(GetCash(anna) == 10000 - deposit);
	CHECK(anna.Say(L"/insurance none") ==
	    Lines {std::format(L"Your ship, equipment, ammo, nanobots and shield batteries are insured. The deposit is {} credits.", ToMoneyStr(deposit)),
	        L"You can only change it at a base."});

	LoseEverything(anna);
	anna.Land("li01_01_base");
	const uint cost = 165 + gunCost + 2 * 50;
	CHECK(anna.Read() ==
	    Lines {std::format(L"The insurance has restored your ship for {} credits. You get {} back.", ToMoneyStr(cost), ToMoneyStr(deposit - cost))});
	CHECK(GetCash(anna) == 10000 - cost);
	CHECK(Players[anna.client].fRelativeHealth == 1.0f);
	CHECK(Hk::Player::CountCargo(anna.client, CreateID(NANOBOT)) == 5);
	REQUIRE(FindGun(anna));
	CHECK(FindGun(anna)->iArchId == CreateID(GUN));

	anna.Launch();
	(void)anna.Read();
	anna.Land("li01_01_base");
	CHECK(anna.Read() == Lines {std::format(L"The insurance pays back your deposit of {} credits.", ToMoneyStr(deposit))});
	CHECK(GetCash(anna) == 10000 - cost);
}

TEST_CASE("Insurance: players choose what is insured")
{
	const LoadedPlugin plugin("insurance", R"({"defaultCover": "None"})");
	const Player anna(L"Anna");
	Equip(anna);
	CHECK(anna.Say(L"/insurance") == Lines {L"Your ship is not insured."});
	anna.Launch();
	CHECK(anna.Read().empty());
	CHECK(anna.Say(L"/insurance") == Lines {L"Your ship is not insured."});
	anna.Land("li01_01_base");
	CHECK(GetCash(anna) == 10000);

	CHECK(anna.Say(L"/insurance consumables").front() == L"Your ship, ammo, nanobots and shield batteries are insured.");
	anna.Launch();
	LoseEverything(anna);
	anna.Land("li01_01_base");
	CHECK(GetCash(anna) == 10000 - 165 - 2 * 50);
	CHECK(Hk::Player::CountCargo(anna.client, CreateID(NANOBOT)) == 5);
	CHECK(!FindGun(anna));

	RunAsAdmin(L"setcash Anna 100");
	(void)anna.Read();
	anna.Launch();
	const auto lines = anna.Read();
	REQUIRE(lines.size() == 2); // the first one says how much is missing
	CHECK(lines[1] == L"Your ship is not insured.");
	CHECK(GetCash(anna) == 100);
}

TEST_CASE("Insurance: the server saves the deposit, and what the player got back")
{
	const LoadedPlugin plugin("insurance");
	Player anna(L"Anna");
	Equip(anna);
	const auto reconnect = [&anna] {
		Hk::Player::SaveChar(anna.client);
		anna.Leave();
		anna.ComeBack();
		anna.Select(L"Anna");
	};

	anna.Launch();
	const uint cash = GetCash(anna);
	CHECK(cash < 10000);
	reconnect();
	CHECK(GetCash(anna) == cash);
	anna.Launch(); // they come back in space, and don't pay a second time
	CHECK(GetCash(anna) == cash);
	LoseEverything(anna);
	Hk::Ini::SetCharacterIni(anna.client, L"insurance.item2", L"12345 3 "); // a mod can remove an item while the player is in space
	Hk::Ini::SetCharacterIni(anna.client, L"insurance.item3", L"12345 1 HpWeapon02");
	anna.Land("li01_01_base");
	reconnect();
	CHECK(FindGun(anna));
	CHECK(Hk::Player::CountCargo(anna.client, CreateID(NANOBOT)) == 5);
	CHECK(GetCash(anna) > cash);
}
