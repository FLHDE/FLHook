#include "Test.hpp"

TEST_CASE("Reputation Rules: tags and items decide what factions think of a player")
{
	const LoadedPlugin plugin("reputation_rules", R"({"tags": {"[LN]": [{"faction": "li_n_grp", "limit": "AtLeast", "value": 0.8}]},
		"items": {"power": [{"faction": "fc_x_grp", "limit": "AtMost", "value": -0.5}, {"faction": "li_n_grp", "limit": "AtMost", "value": 0.2}]}})");
	const auto getReputation = [](const Player& player, const wchar_t* faction) {
		return doctest::Approx(Hk::Player::GetRep(player.client, faction).value());
	};
	const Player anna(L"[LN]Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"setrep Bob li_n_grp 0.9");
	anna.Launch();
	bob.Launch();
	CHECK(getReputation(anna, L"li_n_grp") == 0.8f); // tags count more than items
	CHECK(getReputation(anna, L"fc_x_grp") == -0.5f);
	CHECK(getReputation(bob, L"li_n_grp") == 0.2f);

	RunAsAdmin(L"setrep Bob li_n_grp 0.1");
	bob.Land("li01_01_base");
	CHECK(getReputation(bob, L"li_n_grp") == 0.1f); // this is allowed
}

/**
 * @brief Tells the game that a ship was destroyed, as if it had created this ship itself. It does not change reputations for other ships.
 * @param ship The ship.
 * @param killerShip The ship that has destroyed it.
 */
static void Destroy(uint ship, uint killerShip)
{
	const char* call = CONTENT_ADDR(0xBDA11);
	const auto function = call + 5 + *reinterpret_cast<const int*>(call + 1);
	const uint object[] = {0, ship};
	reinterpret_cast<void(__stdcall*)(const uint*, const uint*)>(function)(object, &killerShip);
}

TEST_CASE("Reputation Rules: groups can share the reputation for what they destroy")
{
	const LoadedPlugin plugin("reputation_rules", R"({"shareWithGroup": true, "shareDistance": 5000})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player berta(L"Berta");
	const auto getReputation = [](const Player& player, const wchar_t* faction) {
		return Hk::Player::GetRep(player.client, faction).value();
	};
	for (const auto* player : {&anna, &bob, &berta})
	{
		RunAsAdmin(std::format(L"setrep {} li_n_grp 0", player->name));
		RunAsAdmin(std::format(L"setrep {} fc_x_grp 0", player->name));
		player->Launch();
	}
	bob.JoinGroup(anna);
	berta.JoinGroup(anna);

	// Berta is too far away
	const Matrix noRotation = EulerMatrix({0, 0, 0});
	for (int i = 0; i < 2; i++)
	{
		berta.SendPosition({60000, 0, 0}, noRotation);
		Wait(1);
	}

	Destroy(CreateNpc("fc_x_grp"), GetShip(anna));
	CHECK(getReputation(anna, L"fc_x_grp") == doctest::Approx(-0.05f));
	CHECK(getReputation(anna, L"li_n_grp") == doctest::Approx(0.025f));
	CHECK(getReputation(bob, L"fc_x_grp") == doctest::Approx(-0.05f));
	CHECK(getReputation(bob, L"li_n_grp") == doctest::Approx(0.025f));
	CHECK(getReputation(berta, L"fc_x_grp") == 0);

	Destroy(GetShip(berta), CreateNpc("li_n_grp")); // nothing happens if it wasn't a player

	RunAsAdmin(L"setrep Bob fc_x_grp -0.88");
	Destroy(CreateNpc("fc_x_grp"), GetShip(anna));
	CHECK(getReputation(bob, L"fc_x_grp") == doctest::Approx(-0.9f)); // the game does not go beyond that
}
