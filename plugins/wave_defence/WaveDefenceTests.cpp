#include "../npc_control/NPCControl.hpp"
#include "Test.hpp"
#include "WaveDefence.hpp"

// The guards belong to the faction of new players, so they are only enemies because of the plugin.
constexpr auto NPCS = R"({"npcs": {"guard": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "li_n_grp", "pilot": "pilot_pirate_ace",
	"voice": "deep", "head": "bald", "body": "tall", "accessory": "hat"}}})";
constexpr auto SOLARS = R"({"solars": {"station": {"archetype": "largestation1", "nameId": 1}}})";
constexpr auto WAVES = R"({"pause": 5, "battlefields": [{"system": "li01", "position": {"x": 0, "y": 0, "z": 60000}, "waves": [
	{"npcs": {"guard": 1}, "npcsPerPlayer": {"guard": 2}, "solars": {}, "reward": 500, "startLine": {"npc": "guard", "line": "hello"},
		"endLine": {"npc": "guard", "line": "goodbye"}},
	{"npcs": {}, "npcsPerPlayer": {}, "solars": {"station": 1}, "reward": 700}]}]})";

/** @brief Finds the ships and solars that appear from now on. What other tests have left in space does not count. */
class NewObjects
{
	std::set<uint> old_ = FindAll();

	/**
	 * @brief Finds all ships and solars.
	 * @return Their IDs.
	 */
	static std::set<uint> FindAll()
	{
		std::set<uint> ids;
		for (const auto kind : {CObject::CSHIP_OBJECT, CObject::CSOLAR_OBJECT})
		{
			for (const auto* object = CObject::FindFirst(kind); object; object = CObject::FindNext())
			{
				if (const uint id = static_cast<const CSimple*>(object)->get_id(); pub::SpaceObj::ExistsAndAlive(id) == 0)
					ids.insert(id);
			}
		}
		return ids;
	}

  public:
	/**
	 * @brief Finds the new ones that still exist.
	 * @return Their IDs.
	 */
	std::vector<uint> Get() const
	{
		std::vector<uint> ids;
		std::ranges::set_difference(FindAll(), old_, std::back_inserter(ids));
		return ids;
	}
};

/**
 * @brief Finds how far a player is from the battlefield.
 * @param player The player.
 * @return The distance in metres.
 */
static float GetDistance(const Player& player)
{
	return Hk::Math::Distance3D(Hk::Solar::GetLocation(GetShip(player), IdType::Ship).value().first, {0, 0, 60000});
}

/**
 * @brief Counts what the server has sent to a player about some things since the last time.
 * @param player The player.
 * @param nicknames The nicknames of the things, for example a sound. Only packets with all of them count.
 * @return The number of packets.
 */
static int CountPackets(const Player& player, const std::vector<std::string>& nicknames)
{
	return static_cast<int>(std::ranges::count_if(FakeNetwork::TakePackets(player.client), [&nicknames](const auto& packet) {
		return std::ranges::all_of(nicknames, [&packet](const auto& nickname) {
			const uint id = CreateID(nickname.c_str());
			return !std::ranges::search(packet, std::as_bytes(std::span(&id, 1))).empty();
		});
	}));
}

TEST_CASE("Wave Defence: a group fights against several waves")
{
	const LoadedPlugin npcs("npc_control", NPCS);
	const LoadedPlugin solars("solar_control", SOLARS);
	const LoadedPlugin plugin("wave_defence", WAVES);
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.JoinGroup(anna);
	anna.Launch();
	bob.Launch();
	const uint cash = GetCash(anna);
	const NewObjects enemies;

	(void)bob.Read();
	CHECK(anna.Say(L"/wave") == Lines {L"The battle starts in 5 seconds. You will be moved to the battlefield."});
	CHECK(bob.Read() == Lines {L"The battle starts in 5 seconds. You will be moved to the battlefield."});
	CHECK(bob.Say(L"/wave") == Lines {L"There already is a battle in this system. Wait until it is over."});
	Wait(6);
	CHECK(enemies.Get().size() == 5); // one, and two for each player
	(void)anna.Read();
	(void)bob.Read();
	CHECK(GetDistance(anna) < 2500);
	CHECK(GetDistance(bob) < 2500);
	CHECK(GetDistance(anna) != GetDistance(bob));

	int annasReputation = 0;
	pub::Player::GetRep(anna.client, annasReputation);
	for (const uint enemy : enemies.Get())
	{
		int reputation = 0;
		float attitude = 0;
		pub::SpaceObj::GetRep(enemy, reputation);
		pub::Reputation::GetAttitude(reputation, annasReputation, attitude);
		CHECK(attitude == doctest::Approx(-0.9));
	}

	while (enemies.Get().size() > 1)
		anna.Shoot(enemies.Get().front(), 1000);
	Wait(1);
	CHECK(anna.Read().empty());
	anna.Shoot(enemies.Get().front(), 1000);
	Wait(1);
	CHECK(anna.Read() == Lines {L"Wave 1 complete. Reward: 500 credits."});
	CHECK(bob.Read() == Lines {L"Wave 1 complete. Reward: 500 credits."});
	CHECK(GetCash(anna) == cash + 500);

	// Ships that have nothing to do with the battle don't end the next wave
	anna.Shoot(CreateNpc("fc_x_grp"), 1000);
	Wait(2);
	CHECK(anna.Read().empty());
	Wait(4);
	REQUIRE(enemies.Get().size() == 1);
	CHECK(anna.Read().empty());

	pub::SpaceObj::SetRelativeHealth(enemies.Get().front(), 0);
	Wait(1);
	CHECK(anna.Read() == Lines {L"Wave 2 complete. Reward: 700 credits.", L"Anna and their team have defeated all waves in a Wave Defence battle."});
	CHECK(GetCash(anna) == cash + 1200);
	CHECK(GetCash(bob) == GetCash(anna));

	CHECK(anna.Say(L"/wave") == Lines {L"The battle starts in 5 seconds. You will be moved to the battlefield."});
}

TEST_CASE("Wave Defence: players who die or leave are out of the battle")
{
	const LoadedPlugin npcs("npc_control", NPCS);
	const LoadedPlugin solars("solar_control", SOLARS);
	const LoadedPlugin plugin("wave_defence", WAVES);
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	bob.JoinGroup(anna);
	cleo.JoinGroup(anna);
	anna.Launch();
	bob.Launch();
	cleo.Launch();
	const NewObjects enemies;
	anna.Say(L"/wave");
	Wait(6);
	CHECK(enemies.Get().size() == 7);
	(void)anna.Read();
	(void)cleo.Read();

	DestroyShip(bob, DamageCause::Gun);
	(void)FakeNetwork::TakePackets(bob.client);
	Wait(1);
	CHECK(anna.Read().back() == L"Bob is out of the battle.");
	CHECK(CountPackets(bob, {"music_failure"}) == 1);

	RunAsAdmin(L"beam Anna li03_01_base"); // in another system
	Wait(1);
	CHECK(cleo.Read().back() == L"Anna is out of the battle.");
	CHECK(enemies.Get().size() == 7);

	const uint cash = GetCash(bob);
	cleo.Leave();
	Wait(1);
	CHECK(enemies.Get().empty());
	Wait(6);
	CHECK(enemies.Get().empty());
	CHECK(GetCash(bob) == cash);
}

TEST_CASE("Wave Defence: not everyone can start a battle")
{
	const LoadedPlugin plugin("wave_defence", WAVES);
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/wave") == Lines {L"You have to be in space."});
	anna.Launch();
	SUBCASE("others are in the system")
	{
		const Player bob(L"Bob");
		CHECK(anna.Say(L"/wave") == Lines {L"There are players in this system who are not in your group."});
		bob.JoinGroup(anna);
		CHECK(anna.Say(L"/wave") == Lines {L"Bob has to be in space in this system, too."});
	}
	SUBCASE("players in other systems don't matter, but the plugins for the enemies are missing")
	{
		const Player bob(L"Bob");
		bob.Launch();
		RunAsAdmin(L"beam Bob li03_01_base");
		bob.Land("li03_01_base");
		CHECK(anna.Say(L"/wave") == Lines {L"There can't be a battle now. Please tell an admin about it."});
	}
	SUBCASE("the system has no battlefield")
	{
		(void)plugin.ChangeSettings(R"({"battlefields": [{"system": "li02"}]})");
		CHECK(anna.Say(L"/wave") == Lines {L"There is no battlefield in this system."});
	}
}

TEST_CASE("Wave Defence: nobody gets a reward for a wave without enemies")
{
	const LoadedPlugin npcs("npc_control", NPCS);
	const LoadedPlugin solars("solar_control", SOLARS);
	const LoadedPlugin plugin(
	    "wave_defence", R"({"battlefields": [{"system": "li01", "waves": [{"npcs": {"gaurd": 1}, "npcsPerPlayer": {}, "reward": 500}]}]})");
	const Player anna(L"Anna");
	anna.Launch();
	const uint cash = GetCash(anna);
	anna.Say(L"/wave");
	(void)TakeConsole();
	Wait(6);
	CHECK(anna.Read() == Lines {L"The battle is over, because there are no enemies. Please tell an admin about it."});
	CHECK(TakeConsole().back().ends_with("The battle in li01 has ended, because no enemy of wave 1 could be created."));
	CHECK(GetCash(anna) == cash);
}

TEST_CASE("Wave Defence: the enemies talk on the radio")
{
	const LoadedPlugin npcs("npc_control", NPCS);
	const LoadedPlugin solars("solar_control", SOLARS);
	const LoadedPlugin plugin("wave_defence", WAVES);
	const Player anna(L"Anna");
	anna.Launch();
	const NewObjects enemies;
	anna.Say(L"/wave");
	Wait(4);
	(void)FakeNetwork::TakePackets(anna.client);
	Wait(2);
	CHECK(CountPackets(anna, {"hello", "deep", "bald", "tall", "hat"}) == 1);
	while (!enemies.Get().empty())
		anna.Shoot(enemies.Get().front(), 1000);
	Wait(1);
	CHECK(CountPackets(anna, {"goodbye", "deep", "bald", "tall", "hat"}) == 1); // its ship isn't there anymore
}

TEST_CASE("Wave Defence: an admin can change the settings or unload plugins during a battle")
{
	const LoadedPlugin solars("solar_control", SOLARS);
	const Player anna(L"Anna");
	anna.Launch();
	const NewObjects enemies;
	{
		std::optional<LoadedPlugin> npcs(std::in_place, "npc_control", NPCS);
		const LoadedPlugin plugin("wave_defence", WAVES);
		anna.Say(L"/wave");
		Wait(6);
		CHECK(enemies.Get().size() == 3);

		(void)plugin.ChangeSettings(R"({"battlefields": []})");
		Wait(1);
		CHECK(enemies.Get().size() == 3);
		npcs.reset();
		Wait(1);
		CHECK(enemies.Get().size() == 3);
	}
	CHECK(enemies.Get().empty()); // the plugin has removed them
}

TEST_CASE("Wave Defence: the NPCs of the example are in the settings")
{
	const Plugins::WaveDefence::Config config;
	const Plugins::NPCControl::Config npcControl;
	REQUIRE(config.battlefields.size() == 1);
	CHECK(config.battlefields.front().waves.size() == 5);
	for (const auto& wave : config.battlefields.front().waves)
	{
		for (const auto& counts : {wave.npcs, wave.npcsPerPlayer})
		{
			for (const auto& [name, count] : counts)
			{
				INFO("NPC: ", ToNarrow(name));
				CHECK(npcControl.npcs.contains(name));
			}
		}

		// Its leader is one of the enemies
		INFO("leader: ", ToNarrow(wave.startLine.npc));
		CHECK(wave.npcs.contains(wave.startLine.npc));
		CHECK(wave.endLine.npc == wave.startLine.npc);
	}
}
