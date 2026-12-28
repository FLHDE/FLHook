#include "Missions.hpp"
#include "Test.hpp"

/** @brief The plugin with mission files. At the end of the test, all missions end, so that nothing of them stays in space. */
class LoadedMissions
{
	LoadedPlugin plugin_ {"missions"};

  public:
	/**
	 * @brief Writes a mission file, and lets the plugin read it.
	 * @param file What is in the file.
	 */
	explicit LoadedMissions(const std::string& file) { Load(file); }

	/**
	 * @brief Writes another mission file, and lets the plugin read it.
	 * @param file What is in the file. If it is empty, there are no missions.
	 */
	static void Load(const std::string& file)
	{
		TakeConsole();
		std::filesystem::create_directories("config/missions");
		std::ofstream("config/missions/test.ini") << file;
		RunAsAdmin(L"reloadplugin missions");
		IServerImplHook::Update();
	}

	~LoadedMissions() { Load(""); }
	LoadedMissions(const LoadedMissions&) = delete;
	LoadedMissions& operator=(const LoadedMissions&) = delete;
};

/**
 * @brief Finds where something is.
 * @param object The ship or the solar.
 * @return The position.
 */
static Vector GetPosition(uint object)
{
	Vector position {};
	Matrix rotation {};
	pub::SpaceObj::GetLocation(object, position, rotation);
	return position;
}

/**
 * @brief Finds what the console says about missions.
 * @return The lines without the time.
 */
static std::vector<std::string> TakeWarnings()
{
	auto lines = TakeConsole();
	std::erase_if(lines, [](const std::string& line) { return line.find("test.ini") == std::string::npos; });
	for (auto& line : lines)
		line = line.substr(line.find("test.ini"));
	return lines;
}

TEST_CASE("Missions: the console says what is wrong in the mission files")
{
	const LoadedMissions missions(R"(
[Mission]
nickname = broken
initstate = yes

[MsnNpc]
nickname = pirate
system = li09
npc_ship = nothing

[Trigger]
nickname = start
Cnd_Nothing = 5
Act_ActTrig = end
Act_SpawnShip = pirate
colour = red

[Something]
nickname = 5

[ObjList]
Idle

[MsnSolar]
nickname = wreck
system = li01
archetype = largestation1
loadout = nothing
faction = nobody

[NpcShipArch]
nickname = pirate
level = dangerous
ship_archetype = ge_fighter
pilot = pilot_pirate_ace
)");
	const std::vector<std::string> expected {"test.ini, line 4: 'yes' is not one of these: active, inactive.",
	    "test.ini, line 33: 'dangerous' is not a level. It is a number, or a number after a d, for example d5.",
	    "test.ini, line 8: there is no system with the name 'li09'.",
	    "test.ini, line 9: there is no [NpcShipArch] with the name 'nothing'.",
	    "test.ini, line 6: this NPC can't be created, because it needs an npc_ship and a system.",
	    "test.ini, line 13: there is no condition with the name 'Cnd_nothing'.",
	    "test.ini, line 16: 'colour' does not belong into [trigger].",
	    "test.ini, line 18: there is no section [something].",
	    "test.ini, line 21: the nickname is missing.",
	    "test.ini, line 28: there is no loadout with the name 'nothing'.",
	    "test.ini, line 29: there is no faction with the name 'nobody'.",
	    "test.ini, line 14: the mission has no trigger with the name 'end'."};
	CHECK(TakeWarnings() == expected);
	CHECK(RunAsAdmin(L"missionlist") == Lines {L"broken: is not running", L"1 mission"});
}

TEST_CASE("Missions: nothing happens without missions")
{
	const LoadedMissions missions("");
	CHECK(RunAsAdmin(L"missionlist") == Lines {L"0 missions"});
	CHECK(RunAsAdmin(L"missionstart rescue").front().starts_with(L"There is no mission rescue."));
}

TEST_CASE("Missions: players find a mission in space, fight and get a reward")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.JoinGroup(anna);
	anna.Launch();
	bob.Launch();
	const NewObjects objects;
	const LoadedMissions missions(R"(
[Mission]
nickname = rescue
initstate = active

[MsnSolar]
nickname = wreck
string_id = 2
system = li01
position = 0, 0, 60000
archetype = largestation1
faction = li_n_grp

[MsnNpc]
nickname = leader
system = li01
npc_ship = fc_x_fighter
faction = fc_x_grp
label = enemies

[MsnNpc]
nickname = wingman
string_id = 220
system = li01
npc_ship = fc_x_fighter
faction = fc_x_grp
label = enemies

[MsnFormation]
nickname = pirates
formation = pair
ship = leader
ship = wingman
position = 0, 0, 61000

[Trigger]
nickname = start
initstate = active
Act_SpawnSolar = wreck
Act_ActTrig = arrival

[Trigger]
nickname = arrival
Cnd_DistVec = stranger, 0, 0, 60000, 500, li01
Act_AddLabel = activator, pilots
Act_ChatMsg = pilots, Protect the wreck, pilot!
Act_SpawnFormation = pirates
Act_ActTrig = victory

[Trigger]
nickname = victory
Cnd_Destroyed = enemies, -1, explode
Act_AdjAcct = pilots, 1000
Act_AdjRep = pilots, li_n_grp, 0.1
Act_ChatMsg = pilots, The pirates are gone.
Act_SetMsnResult = success
Act_TerminateMsn
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	CHECK(RunAsAdmin(L"missionlist") == Lines {L"rescue: is running with 0 players and 1 object, and waits for arrival", L"1 mission"});
	REQUIRE(objects.Get().size() == 1);
	CHECK(GetPosition(objects.Get()[0]).z == 60'000);
	(void)anna.Read();
	(void)bob.Read();

	const uint cash = GetCash(anna);
	Wait(1);
	CHECK(anna.Read().empty());
	for (int i = 0; i < 2; i++)
		anna.SendPosition({0, 0, 60'300}, EulerMatrix({0, 0, 0}));
	Wait(1);
	CHECK(anna.Read() == Lines {L"Protect the wreck, pilot!"});
	CHECK(bob.Read().empty());
	CHECK(RunAsAdmin(L"missionlist").front() == L"rescue: is running with 1 player and 3 objects, and waits for victory");

	auto pirates = objects.Get();
	REQUIRE(pirates.size() == 3);
	std::erase_if(pirates, [](uint id) { return !FindShip(id); });
	REQUIRE(pirates.size() == 2);
	CHECK(Hk::Math::Distance3D(GetPosition(pirates[0]), GetPosition(pirates[1])) == doctest::Approx(100).epsilon(0.2));

	anna.Shoot(pirates[0], 1000);
	Wait(1);
	CHECK(anna.Read().empty());
	anna.Shoot(pirates[1], 1000);
	Wait(1);
	CHECK(anna.Read() == Lines {L"The pirates are gone."});
	CHECK(GetCash(anna) == cash + 1000);
	CHECK(GetCash(bob) == cash);
	CHECK(RunAsAdmin(L"missionlist").front() == L"rescue: is not running");
	CHECK(objects.Get().empty());
}

TEST_CASE("Missions: admins can start and stop missions and their triggers")
{
	const Player anna(L"Anna");
	const LoadedMissions missions(R"(
[Mission]
nickname = Party

[Trigger]
nickname = welcome
initstate = active
Cnd_OnBase = stranger, li01_01_base
Act_AddLabel = activator, guests

[Trigger]
nickname = Goodbye
repeatable = manual
Act_ChatMsg = guests, Bye, and come back soon
)");
	CHECK(RunAsAdmin(L"missionlist").front() == L"Party: is not running");
	CHECK(RunAsAdmin(L"missionstop party").front().starts_with(L"The mission party is not running."));
	CHECK(RunAsAdmin(L"missionstart party") == Lines {L"Started Party."});
	CHECK(RunAsAdmin(L"missionstart party") == Lines {L"The mission party is running already."});
	Wait(1);
	CHECK(RunAsAdmin(L"triggerstart party nothing") == Lines {L"The mission Party has no trigger nothing."});
	for (int i = 0; i < 2; i++)
	{
		CHECK(RunAsAdmin(L"triggerstart party goodbye") == Lines {L"Switched Goodbye on."});
		Wait(1);
		CHECK(anna.Read() == Lines {L"Bye, and come back soon"});
	}
	CHECK(RunAsAdmin(L"missionlist").front() == L"Party: is running with 1 player and 0 objects, and waits for nothing");
	CHECK(RunAsAdmin(L"missionstop party") == Lines {L"Ended Party."});
	CHECK(RunAsAdmin(L"missionlist").front() == L"Party: is not running");
}

TEST_CASE("Missions: triggers can happen again, and count for one player only")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Launch();
	bob.Launch();
	(void)anna.Read(); // this takes a while, because it also answers that the ship was moved
	(void)bob.Read();
	const LoadedMissions missions(R"(
[Mission]
nickname = race
initstate = active

[Trigger]
nickname = join
initstate = active
repeatable = auto
Cnd_InSpace = stranger, li01
Act_AddLabel = activator, racers
Act_ActTrigBranch = goal

[Trigger]
nickname = goal
Cnd_DistVec = racers, 0, 60000, 0, 500, li01
Act_ChatMsg = activator, You have reached the goal.

[Trigger]
nickname = clock
initstate = active
repeatable = auto
Cnd_Timer = 5
Act_ChatMsg = racers, Hurry up!

[Trigger]
nickname = left
initstate = active
Cnd_LeaveMsn = racers
Act_ChatMsg = racers, Somebody has left.
)");
	Wait(1);
	CHECK(RunAsAdmin(L"missionlist").front() == L"race: is running with 2 players and 0 objects, and waits for join, clock, left, goal, goal");
	for (int i = 0; i < 2; i++)
		bob.SendPosition({0, 60'000, 0}, EulerMatrix({0, 0, 0}));
	Wait(1);
	CHECK(anna.Read().empty());
	CHECK(bob.Read() == Lines {L"You have reached the goal."});
	Wait(5);
	CHECK(anna.Read() == Lines {L"Hurry up!"});
	Wait(5);
	CHECK(anna.Read() == Lines {L"Hurry up!"});
	RunAsAdmin(L"triggerstop race clock");
	Wait(6);
	CHECK(anna.Read().empty());

	bob.Leave();
	Wait(1);
	CHECK(anna.Read() == Lines {L"Somebody has left."});
	CHECK(RunAsAdmin(L"missionlist").front() == L"race: is running with 1 player and 0 objects, and waits for join, goal");
}

/** @brief The answer of a mission board, as the server sends it. */
struct BoardAnswer final
{
	uint number;
	uint base;
	bool isAccepted;
};

/**
 * @brief Opens the mission board, like the game does it.
 * @param player The player. They are on Planet Manhattan.
 * @return The numbers of the missions on it.
 */
static std::vector<uint> OpenBoard(const Player& player)
{
	constexpr ushort OFFER = 0x200 | FLPacket::FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER;
	FakeNetwork::TakePackets(player.client);
	hookClient->Send_FLPACKET_SERVER_GFCOMPLETEMISSIONCOMPUTERLIST(player.client, CreateID("li01_01_base"));
	std::vector<uint> numbers;
	for (const auto& packet : FakeNetwork::TakePackets(player.client))
	{
		if (*reinterpret_cast<const ushort*>(packet.data()) != OFFER)
			continue;
		uint number = 0;
		memcpy(&number, packet.data() + 2 + 4 + 8, sizeof(number));
		numbers.push_back(number);
	}
	return numbers;
}

/**
 * @brief Accepts a mission on the board.
 * @param player The player.
 * @param number The number of the mission.
 * @return True if the player gets it.
 */
static bool Accept(const Player& player, uint number)
{
	constexpr ushort ANSWER = 0x200 | FLPacket::FLPACKET_SERVER_GFMISSIONVENDORACCEPTANCE;
	constexpr ulong MISSION_BOARD = 2;
	FakeNetwork::TakePackets(player.client);
	GetServer().MissionResponse(number, MISSION_BOARD, true, player.client);
	for (const auto& packet : FakeNetwork::TakePackets(player.client))
	{
		if (*reinterpret_cast<const ushort*>(packet.data()) == ANSWER)
			return packet[packet.size() - 7] != std::byte {0};
	}
	return false;
}

TEST_CASE("Missions: groups get missions from the mission board")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	bob.JoinGroup(anna);
	const LoadedMissions missions(R"(
[Mission]
nickname = job
offer_type = DestroyShips
offer_target_system = li01
offer_faction = li_n_grp
offer_title_id = 1
offer_description_id = 2
offer_reward = 5000
offer_bases = li01_01_base
reoffer = onfail
reoffer_delay = 10

[Trigger]
nickname = start
initstate = active
Cnd_InSpace = players, li01
Act_ChatMsg = players, Go!
Act_ChatMsg = initial_player, You are the leader.

[Trigger]
nickname = empty
initstate = active
Cnd_Count = players, 0
Act_TerminateMsn
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	CHECK(RunAsAdmin(L"missionlist").front() == L"job: is offered");
	const auto numbers = OpenBoard(anna);
	REQUIRE(numbers.size() == 1);

	// While Anna still looks at the board, Cleo gets a new one from the game, so ours has another number there
	std::array<uint, 5> offerOfGame {1, CreateID("li01_01_base"), numbers[0]};
	hookClient->Send_FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER(cleo.client, offerOfGame.data(), sizeof(offerOfGame));
	const auto laterNumbers = OpenBoard(cleo);
	CHECK(laterNumbers == std::vector {numbers[0] + 1});
	CHECK(Accept(anna, numbers[0]));
	CHECK(RunAsAdmin(L"missionlist").front() == L"job: is running with 2 players and 0 objects, and waits for start, empty");
	CHECK(OpenBoard(cleo).empty());
	CHECK_FALSE(Accept(cleo, laterNumbers[0]));
	CHECK_FALSE(Accept(bob, numbers[0]));

	uint mission = 0;
	pub::Player::GetMsnID(bob.client, mission);
	CHECK(mission != 0);
	(void)anna.Read();
	(void)bob.Read();
	anna.Launch();
	Wait(1);
	CHECK(anna.Read() == Lines {L"Go!", L"You are the leader."});
	CHECK(bob.Read() == Lines {L"Go!"});

	GetServer().AbortMission(bob.client, mission);
	pub::Player::GetMsnID(bob.client, mission);
	CHECK(mission == 0);
	GetServer().AbortMission(anna.client, 0);
	Wait(1);
	CHECK(RunAsAdmin(L"missionlist").front() == L"job: is offered");
	CHECK(OpenBoard(cleo).empty());
	Wait(10);
	CHECK(OpenBoard(cleo) == laterNumbers);
}

/**
 * @brief Finds which docks a player was told about, or other packets of one type.
 * @param player The player.
 * @param nickname What the packets are about.
 * @return True if there is at least one.
 */
static bool HasHeardAbout(const Player& player, const std::string& nickname)
{
	return CountPackets(player, {nickname}) > 0;
}

TEST_CASE("Missions: NPCs talk on the radio, one after the other")
{
	const Player anna(L"Anna");
	anna.Launch();
	(void)anna.Read();
	const LoadedMissions missions(R"(
[Mission]
nickname = talk
initstate = active

[MsnNpc]
nickname = pilot
system = li01
position = 0, 0, 50000
npc_ship = fc_x_fighter
faction = fc_x_grp

[Dialog]
nickname = conversation
ethersender = base, deep, 1, bald, tall, hat
line = question, pilots, pilot, hello, goodbye, 0.5, true
line = answer, pilots, base, goodbye

[Trigger]
nickname = start
initstate = active
Act_AddLabel = stranger, pilots
Act_SpawnShip = pilot
Act_StartDialog = conversation

[Trigger]
nickname = after_answer
initstate = active
Cnd_CommComplete = answer
Act_ChatMsg = pilots, That was the answer.
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	Wait(1);
	CHECK(CountPackets(anna, {"hello", "goodbye", "deep_m01"}) == 1);
	GetServer().CommComplete(0, GetShip(anna), CreateID("hello"), static_cast<CommResult>(0));
	Wait(1);
	CHECK_FALSE(HasHeardAbout(anna, "goodbye"));
	GetServer().CommComplete(0, GetShip(anna), CreateID("goodbye"), static_cast<CommResult>(0));
	IServerImplHook::Update();
	IServerImplHook::Update();
	CHECK(CountPackets(anna, {"goodbye", "deep"}) == 1);

	// Without an answer from the game, it is over after a while
	Wait(5);
	CHECK(anna.Read().empty());
	Wait(6);
	CHECK(anna.Read() == Lines {L"That was the answer."});
}

TEST_CASE("Missions: NPCs follow their orders while somebody is there")
{
	const NewObjects objects;
	const LoadedMissions missions(R"(
[Mission]
nickname = flight
initstate = active

[NpcShipArch]
nickname = racer
archetype = ge_fighter
loadout = MP_ge_fighter
pilot = pilot_pirate_ace
state_graph = FIGHTER
level = 7

[MsnNpc]
nickname = first
system = li01
position = 0, 0, 70000
npc_ship = racer
faction = li_n_grp
label = racers

[MsnNpc]
nickname = second
system = li01
position = 300, 0, 70000
npc_ship = racer
faction = li_n_grp
label = racers

[ObjList]
nickname = way
SetPriority = always_execute
MakeNewFormation = pair, second
Delay = 2
GotoVec = goto_no_cruise, 0, 0, 71000, 200
BreakFormation
StayInRange = 0, 0, 71000, 500
SetLifeTime = 3
Idle

[Trigger]
nickname = start
initstate = active
Act_SpawnShip = second, no_ol
Act_SpawnShip = first, way

[Trigger]
nickname = arrival
initstate = active
Cnd_DistVec = racers, 0, 0, 71000, 250, li01
Act_AddLabel = stranger, visitors
Act_ChatMsg = visitors, Somebody has arrived.
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	// Ships have no engines in the world of the tests, so they don't really fly
	constexpr int DELAY = 20;
	constexpr int GOTO = 2;
	const auto ships = objects.Get();
	REQUIRE(ships.size() == 2);
	const uint first = GetPosition(ships[0]).x == 0 ? ships[0] : ships[1];
	const uint second = first == ships[0] ? ships[1] : ships[0];
	Wait(5);
	CHECK(pub::AI::get_behavior_id(first) != DELAY);
	CHECK(pub::AI::get_behavior_id(first) != GOTO);

	const Player anna(L"Anna");
	anna.Launch();
	Wait(1);
	CHECK(pub::AI::get_behavior_id(first) == DELAY);
	(void)anna.Read();
	Wait(1);
	CHECK(pub::AI::get_behavior_id(first) == GOTO);
	Wait(20);
	CHECK(pub::AI::get_behavior_id(first) == GOTO);

	pub::SpaceObj::Relocate(first, CreateID("li01"), {0, 0, 70'900}, EulerMatrix({0, 0, 0}));
	Wait(1);
	CHECK(anna.Read() == Lines {L"Somebody has arrived."});
	CHECK(pub::AI::get_behavior_id(first) != GOTO);
	Wait(3);
	CHECK(pub::SpaceObj::ExistsAndAlive(first) != 0);
	CHECK(pub::SpaceObj::ExistsAndAlive(second) == 0);
}

TEST_CASE("Missions: things with a life time disappear when nobody is near")
{
	const NewObjects objects;
	const LoadedMissions missions(R"(
[Mission]
nickname = short
initstate = active

[MsnSolar]
nickname = station
system = li02
archetype = largestation1

[MsnNpc]
nickname = guard
system = li02
npc_ship = fc_x_fighter
faction = fc_x_grp

[Trigger]
nickname = start
initstate = active
Act_SpawnSolar = station, 1, 2, 3
Act_SpawnShip = guard, no_ol, 100, 200, 300, 0, 90, 0
Act_SetLifeTime = guard, 5

[Trigger]
nickname = end
initstate = active
Cnd_Timer = 2
Act_TerminateMsn
)");
	REQUIRE(objects.Get().size() == 2);
	Wait(3);
	REQUIRE(objects.Get().size() == 1); // The mission is over, but this one still has some time
	CHECK(GetPosition(objects.Get()[0]).z == doctest::Approx(300));
	Wait(4);
	CHECK(objects.Get().empty());
}

TEST_CASE("Missions: triggers know who has hit and destroyed something")
{
	const Player anna(L"Anna");
	anna.Launch();
	(void)anna.Read();
	const NewObjects objects;
	const LoadedMissions missions(R"(
[Mission]
nickname = target
initstate = active

[MsnNpc]
nickname = drone
system = li01
position = 0, 0, 80000
npc_ship = fc_x_fighter
faction = fc_x_grp

[Trigger]
nickname = start
initstate = active
Act_AddLabel = stranger, pilots
Act_SpawnShip = drone

[Trigger]
nickname = hits
initstate = active
Cnd_ProjHitCount = drone, 3, hull, projectile, pilots
Act_ChatMsg = activator, Three hits

[Trigger]
nickname = half
initstate = active
Cnd_HealthDec = drone, 0.5, inflictor
Act_ChatMsg = activator, Half of it is gone

[Trigger]
nickname = shot
initstate = active
Cnd_Destroyed = drone, 1, explode, pilots, killer
Act_ChatMsg = activator, You win

[Trigger]
nickname = gone
initstate = active
Cnd_Destroyed = drone, 1, vanish
Act_ChatMsg = pilots, It has vanished
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	Wait(1);
	REQUIRE(objects.Get().size() == 1);
	const uint drone = objects.Get()[0];
	anna.Shoot(drone, 100);
	anna.Shoot(drone, 100);
	Wait(1);
	CHECK(anna.Read().empty());
	anna.Shoot(drone, 600);
	Wait(1);
	CHECK(anna.Read() == Lines {L"Three hits", L"Half of it is gone"});
	anna.Shoot(drone, 1000);
	Wait(1);
	CHECK(anna.Read() == Lines {L"You win"});
}

TEST_CASE("Missions: players get objectives, cargo and other things, and lose what belongs to the mission")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.JoinGroup(anna);
	anna.Launch();
	(void)anna.Read();
	const uint cash = GetCash(anna);
	const LoadedMissions missions(R"(
[Mission]
nickname = courier
initstate = active

[Trigger]
nickname = start
initstate = active
Cnd_InSpace = stranger
Act_AddLabel = activator, pilots
Act_LeaveGroup = pilots
Act_AddCargo = pilots, commodity_gold, 3, true
Act_AddCargo = pilots, commodity_food, 2
Act_SetNNObj = pilots, 1, li03, 0, 0, 0, true
Act_Mark = pilots, li01_02, true
Act_LockDock = pilots, li01_01, lock
Act_PlayMusic = pilots, none, none, none, music_test, 1
Act_PlaySoundEffect = pilots, sound_test
Act_PopUpDialog = question, pilots, 1, 2, yes, no
Act_AdjAcct = pilots, -100

[Trigger]
nickname = answer
initstate = active
Cnd_PopUpDialog = pilots, question, no
Act_ChatMsg = activator, You have said no.

[Trigger]
nickname = cargo
initstate = active
Cnd_HasCargo = pilots, commodity_gold, 3, commodity_food
Act_ChatMsg = pilots, Thank you for the food.
Act_RemoveCargo = pilots, commodity_food, 1

[Trigger]
nickname = leave
Act_LeaveMsn = pilots, failure, 1
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	const auto countCargo = [&anna](const char* good) {
		int count = 0;
		int space = 0;
		const auto cargo = Hk::Player::EnumCargo(anna.client, space).value();
		for (const auto& item : cargo)
			count += item.archId == CreateID(good) ? item.count : 0;
		return count;
	};
	Wait(1);
	CHECK(Players.GetGroupID(anna.client) == 0);
	CHECK(countCargo("commodity_gold") == 3);
	CHECK(countCargo("commodity_food") == 1);
	CHECK(GetCash(anna) == cash - 100);
	CHECK(anna.Read() == Lines {L"Thank you for the food."});

	CHECK(anna.AskToDock("li01_01").empty());
	CHECK_FALSE(anna.AskToDock("li01_02").empty());
	GetServer().PopUpDialog(anna.client, CENTER_NO);
	Wait(1);
	CHECK(anna.Read() == Lines {L"You have said no."});

	RunAsAdmin(L"triggerstart courier leave");
	Wait(1);
	CHECK(HasHeardAbout(anna, "music_failure"));
	CHECK(countCargo("commodity_gold") == 0);
	CHECK(countCargo("commodity_food") == 1);
}

TEST_CASE("Missions: the objective shows the way to the next jump gate, and then to the goal")
{
	const Player anna(L"Anna");
	const LoadedMissions missions(R"(
[Mission]
nickname = journey
initstate = active

[Trigger]
nickname = start
initstate = active
Act_AddLabel = stranger, pilots
Act_SetNNObj = pilots, 1, li03, 100, 200, 300, true, li03_01

[Trigger]
nickname = way
Act_NNPath = pilots, 1, li03, 100, 200, 300, true, li03_01
Act_NNPath = pilots, 1

[Trigger]
nickname = leave
Act_LeaveMsn = pilots
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	CHECK(CountPackets(anna, {"li01_to_li03", "li03", "li01_01_base"}) == 1);
	anna.Launch();
	Wait(1);
	FakeNetwork::TakePackets(anna.client);
	Wait(5);
	CHECK_FALSE(HasHeardAbout(anna, "li01_to_li03")); // it is still the same way

	CHECK(RunAsAdmin(L"beam Anna li03_01_base").size() == 1);
	anna.Land("li03_01_base");
	Wait(1);
	CHECK(CountPackets(anna, {"li03_01_base", "li03"}) >= 1);

	// Waypoints would replace the objective
	RunAsAdmin(L"triggerstart journey way");
	FakeNetwork::TakePackets(anna.client);
	Wait(1);
	CHECK_FALSE(HasHeardAbout(anna, "li03"));
}

/**
 * @brief Tells the server that a player is at another place, and waits until the missions have noticed it.
 * @param player The player.
 * @param position The new place.
 */
static void FlyTo(const Player& player, const Vector& position)
{
	for (int i = 0; i < 2; i++) // after one packet, the server thinks that the ship flies on at the speed it came with
		player.SendPosition(position, EulerMatrix({0, 0, 0}));
	Wait(1);
}

TEST_CASE("Missions: the way to the objective goes through trade lanes")
{
	const Player anna(L"Anna");
	anna.Launch();
	RunAsAdmin(L"beam Anna li03_01_base");
	anna.Land("li03_01_base");
	anna.Launch();
	const LoadedMissions missions(R"(
[Mission]
nickname = far_away
initstate = active

[Trigger]
nickname = start
initstate = active
Act_AddLabel = stranger, pilots
Act_SetNNObj = pilots, 1, li03, 150000, 0, 0, true

[Trigger]
nickname = without_lanes
Act_SetNNObj = pilots, 1, li03, 150000, 0, 0, false
)");
	CHECK(TakeWarnings() == std::vector<std::string> {});
	const uint ship = GetShip(anna);
	const uint entrance = CreateID("li03_lane_1");
	const uint middle = CreateID("li03_lane_2");
	const uint exit = CreateID("li03_lane_3");
	const auto countPackets = [&](const std::vector<std::string>& names) {
		return CountPackets(anna, names);
	};
	CHECK(countPackets({"li03_lane_1", "li03_lane_3"}) == 1);
	Wait(5);
	CHECK(countPackets({"li03_lane_3"}) == 0); // it is still the same way

	FlyTo(anna, {35000, 0, 0});
	FakeNetwork::TakePackets(anna.client);
	GetServer().GoTradelane(anna.client, {ship, entrance, middle});
	Wait(3);
	CHECK(countPackets({"li03_lane_3"}) == 1);

	// Somebody has stopped the ship on the way
	FlyTo(anna, {80000, 0, 0});
	GetServer().StopTradelane(anna.client, ship, entrance, middle);
	Wait(2);
	CHECK(countPackets({"li03_lane_2", "li03_lane_3"}) == 1);

	GetServer().GoTradelane(anna.client, {ship, middle, exit});
	FlyTo(anna, {140000, 0, 0});
	GetServer().StopTradelane(anna.client, ship, middle, exit);
	FakeNetwork::TakePackets(anna.client);
	Wait(2);
	CHECK(countPackets({"li03_lane_1"}) == 0);

	FlyTo(anna, {10000, 0, 0});
	Wait(2);
	CHECK(countPackets({"li03_lane_1", "li03_lane_3"}) >= 1);
	RunAsAdmin(L"triggerstart far_away without_lanes");
	Wait(3);
	CHECK(countPackets({"li03_lane_1"}) == 0);
}

/** @brief One of the example missions of the guide. */
class Example
{
	LoadedPlugin plugin_ {"missions"};

  public:
	/**
	 * @brief Copies the file to the missions of the server, and lets the plugin read it. The console must not say anything about mistakes.
	 * @param name The name of the file.
	 */
	explicit Example(const std::string& name)
	{
		std::filesystem::create_directories("config/missions");
		std::filesystem::copy_file(
		    std::filesystem::path(DOCS_FOLDER) / "examples" / "missions" / name, "config/missions/test.ini", std::filesystem::copy_options::overwrite_existing);
		TakeConsole();
		RunAsAdmin(L"reloadplugin missions");
		IServerImplHook::Update();
		CHECK(TakeWarnings().empty());
	}

	~Example() { LoadedMissions::Load(""); }
	Example(const Example&) = delete;
	Example& operator=(const Example&) = delete;
};

/**
 * @brief Finds the new ships. What else is new, such as wrecks, is left out.
 * @param objects The new objects.
 * @return The ships, in the order in which they were created.
 */
static std::vector<uint> FindShips(const NewObjects& objects)
{
	auto ships = objects.Get();
	std::erase_if(ships, [](uint object) { return !FindShip(object); });
	std::ranges::sort(ships);
	return ships;
}

TEST_CASE("Missions: the example with the trap works")
{
	const Player anna(L"Anna");
	anna.Launch();
	(void)anna.Read();
	const NewObjects objects;
	const Example example("rescue.ini");
	const uint cash = GetCash(anna);
	CHECK(FindShips(objects).empty());

	FlyTo(anna, {-30000, 0, 19000});
	CHECK(anna.Read() == Lines {L"It is a trap! Defend yourself."});
	const auto rogues = FindShips(objects);
	REQUIRE(rogues.size() == 2);
	for (const uint rogue : rogues)
		anna.Shoot(rogue, 100000);
	Wait(1);
	CHECK(anna.Read() == Lines {L"They are gone. Here are 10,000 credits for you."});
	CHECK(GetCash(anna) == cash + 10000);
	CHECK(RunAsAdmin(L"missionlist").front() == L"rescue: is not running");
}

TEST_CASE("Missions: the example with the mission board works")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.JoinGroup(anna);
	const Example example("bounty.ini");
	const auto offers = OpenBoard(anna);
	REQUIRE(offers.size() == 1);
	CHECK(Accept(anna, offers[0]));
	anna.Launch();
	bob.Launch();
	(void)anna.Read();
	(void)bob.Read();

	const NewObjects objects;
	const uint cash = GetCash(anna);
	const uint cashOfBob = GetCash(bob);
	FlyTo(anna, {-20000, 0, -12000});
	const auto gang = FindShips(objects);
	REQUIRE(gang.size() == 3);

	anna.Shoot(GetShip(bob), 100000);
	Wait(1);
	CHECK(RunAsAdmin(L"missionlist").front().starts_with(L"bounty: is running with 1 player and 3 objects"));
	for (const uint ship : gang)
		anna.Shoot(ship, 100000);
	Wait(1);
	CHECK(GetCash(anna) == cash + 9000);
	CHECK(GetCash(bob) == cashOfBob);
	CHECK(RunAsAdmin(L"missionlist").front() == L"bounty: is offered");
}

TEST_CASE("Missions: the example with the convoy works")
{
	const Player anna(L"Anna");
	anna.Launch();
	(void)anna.Read();
	const NewObjects objects;
	const Example example("escort.ini");
	const uint cash = GetCash(anna);
	const auto start = [&] {
		RunAsAdmin(L"missionstart escort");
		Wait(1);
		const auto freighters = FindShips(objects);
		REQUIRE(freighters.size() >= 2);
		FlyTo(anna, {-37500, 0, -23500});
		return freighters;
	};

	start();
	GetServer().PopUpDialog(anna.client, CENTER_NO);
	Wait(1);
	CHECK(RunAsAdmin(L"missionlist").front() == L"escort: is not running");

	const auto freighters = start();
	GetServer().PopUpDialog(anna.client, LEFT_YES);
	Wait(1);
	CHECK(RunAsAdmin(L"missionlist").front().find(L"attack, arrived, lost") != std::wstring::npos);
	pub::SpaceObj::Relocate(freighters[0], CreateID("li01"), {-37500, 0, -5000}, EulerMatrix({0, 0, 0}));
	Wait(1);
	CHECK(FindShips(objects).size() == 4);

	pub::SpaceObj::Destroy(freighters[0], DestroyType::VANISH); // like it is when it has docked
	Wait(1);
	CHECK(GetCash(anna) == cash + 20000);
	CHECK(RunAsAdmin(L"missionlist").front() == L"escort: is not running");
}
