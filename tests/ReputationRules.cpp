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
