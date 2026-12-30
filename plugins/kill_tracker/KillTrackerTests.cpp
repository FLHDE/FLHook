#include "Test.hpp"

constexpr auto SETTINGS = R"({
	"showNpcKills": false,
	"showDamage": true,
	"killStreakMessages": [{"kills": 1, "message": "%killer has killed %victim"}, {"kills": 2, "message": "%killer has %kills in a row"}],
	"milestoneMessages": [{"kills": 2, "message": "%killer has killed %kills players"}],
	"titles": [{"kills": 1, "title": "Rookie"}, {"kills": 2, "title": "Hunter"}]
})";

/**
 * @brief Lets a player kill another one, who has just undocked.
 * @param killer The player who shoots.
 * @param victim The other one.
 * @return What the first one can read then.
 */
static Lines Kill(const Player& killer, const Player& victim)
{
	victim.Launch();
	Wait(60);
	(void)killer.Read();
	killer.Shoot(GetShip(victim), 1000);
	victim.GoToCharacterList();
	victim.Select(victim.name);
	return killer.Read();
}

TEST_CASE("Kill Tracker: everyone in the system is told about the kills")
{
	const LoadedPlugin plugin("kill_tracker", SETTINGS);
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();

	CHECK(Kill(bob, anna) == Lines {L"Anna took most hull damage from Bob, 100%", L"Bob has killed Anna", L"Death: Anna was killed by Bob (Gun)"});
	CHECK(Kill(bob, anna) ==
	    Lines {L"Anna took most hull damage from Bob, 100%", L"Bob has 2 in a row", L"Bob has killed 2 players", L"Death: Anna was killed by Bob (Gun)"});

	CHECK(bob.Say(L"/kills") == Lines {L"PvP kills: 2", L"Title: Hunter", L"Level: 1"});
	CHECK(anna.Say(L"/kills Bob").front() == L"PvP kills: 2");
	CHECK(anna.Say(L"/kills") == Lines {L"PvP kills: 0", L"Level: 1"});
}

TEST_CASE("Kill Tracker: kills in a row are only counted for one character")
{
	const LoadedPlugin plugin("kill_tracker", SETTINGS);
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	Kill(bob, anna);

	RunAsAdmin(L"kill Bob");
	bob.GoToCharacterList();
	bob.CreateCharacter(L"Bob2");
	bob.Select(L"Bob2");
	bob.Launch();
	CHECK(Kill(bob, anna)[1] == L"Bob2 has killed Anna");
}

TEST_CASE("Kill Tracker: the ships of NPCs are counted from the file of the character")
{
	const LoadedPlugin plugin("kill_tracker", R"({"showNpcKills": true})");
	Player anna(L"Anna");
	anna.Leave();
	const auto file = Hk::Player::ReadCharacter(L"Anna");
	REQUIRE(file.has_value());
	const auto kills = std::format("\r\n[mPlayer]\r\nship_type_killed = {}, 3\r\nship_type_killed = 1, 2\r\n", CreateID("ge_fighter"));
	REQUIRE(Hk::Player::WriteCharFile(L"Anna", ToWide(file.value().ToText() + kills)).has_value());

	anna.ComeBack();
	anna.Select(L"Anna");
	const auto lines = anna.Say(L"/kills");
	REQUIRE(lines.size() == 4);
	CHECK(lines[0] == L"PvP kills: 0");
	CHECK(lines[1].starts_with(L"NPC kills: "));
	CHECK(lines[1].ends_with(L" 3"));
	CHECK(lines[2] == L"Total kills: 5"); // the other ship doesn't exist anymore
}
