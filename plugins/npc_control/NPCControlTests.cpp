#include "FakeNetwork.hpp"
#include "Test.hpp"

/**
 * @brief Checks whether a player has got something with a nickname from the server since the last time.
 * @param packets What the player has got.
 * @param nickname The nickname.
 * @return True if that is the case.
 */
static bool Contains(const std::vector<FakeNetwork::Packet>& packets, const std::string& nickname)
{
	const uint id = CreateID(nickname.c_str());
	return std::ranges::any_of(packets, [&id](const auto& packet) { return !std::ranges::search(packet, std::as_bytes(std::span(&id, 1))).empty(); });
}

/**
 * @brief Finds an NPC that a plugin has created.
 * @param player The player, whose own ship is not meant.
 * @return Its ship.
 */
static uint FindNpc(const Player& player)
{
	uint npc = 0;
	for (const auto* object = CObject::FindFirst(CObject::CSHIP_OBJECT); object; object = CObject::FindNext())
	{
		if (const uint ship = static_cast<const CSimple*>(object)->get_id(); ship != GetShip(player) && pub::SpaceObj::ExistsAndAlive(ship) == 0)
			npc = ship;
	}
	return npc;
}

/**
 * @brief Describes an NPC for the settings.
 * @param name Its name in the settings.
 * @return The setting.
 */
static std::string DescribeNpc(const std::string& name)
{
	return '"' + name + R"(": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "fc_x_grp", "pilot": "pilot_pirate_ace"})";
}

TEST_CASE("NPC Control: new settings are used at once")
{
	const LoadedPlugin plugin("npc_control", R"({"npcs": {)" + DescribeNpc("rogue") + "}}");
	const Player anna(L"Anna");
	RunAsAdmin(L"setadmin Anna superadmin");
	anna.Launch();
	const int before = CountObjects(CObject::CSHIP_OBJECT);

	CHECK(anna.Say(L".npclist") == Lines {L"Available NPCs: 1", L"|rogue"});
	CHECK(anna.Say(L".aicreate 2 rogue") == Lines {L"Created 2 x rogue."});
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 2);

	CHECK(plugin.ChangeSettings(R"({"npcs": {)" + DescribeNpc("outcast") + "}}") == Lines {L"NPC Control has read its settings again."});
	CHECK(anna.Say(L".npclist") == Lines {L"Available NPCs: 1", L"|outcast"});

	// It still knows the ones from before
	CHECK(anna.Say(L".aidestroy") == Lines {L"Destroyed 2 NPCs."});
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before);
	CHECK(anna.Say(L".aidestroy") == Lines {L"There are no NPCs for this."});
}

TEST_CASE("NPC Control: NPCs that appear when the server starts do not appear again later")
{
	const std::string settings = R"({"npcs": {)" + DescribeNpc("rogue") +
	    R"(}, "startupNpcs": [{"npc": "rogue", "system": "li01", "position": {"x": 0, "y": 0, "z": 0}, "chance": 100}]})";
	const LoadedPlugin plugin("npc_control", settings);
	const int before = CountObjects(CObject::CSHIP_OBJECT);

	CallPluginsAfter(HookedCall::IServerImpl__Startup, SStartupInfo {});
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 1);
	plugin.ChangeSettings(settings);
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 1);

	RunAsAdmin(L"aidestroy");
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before);
}

TEST_CASE("NPC Control: admins can create fleets, and give orders to a single NPC")
{
	const LoadedPlugin plugin("npc_control",
	    R"({"npcs": {)" + DescribeNpc("rogue") + ", " + DescribeNpc("outcast") + R"(}, "fleets": {"pirates": {"npcs": {"rogue": 2, "outcast": 1}}}})");
	const Player anna(L"Anna");
	RunAsAdmin(L"setadmin Anna superadmin");
	const int before = CountObjects(CObject::CSHIP_OBJECT);
	CHECK(anna.Say(L".aifleet pirates") == Lines {L"The player is not in space."});

	anna.Launch();
	CHECK(anna.Say(L".aifleet nobody") == Lines {L"There is no fleet nobody. fleetlist shows them all."});
	CHECK(anna.Say(L".aifleet pirates") == Lines {L"Created the fleet pirates."});
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 4);
	CHECK(anna.Say(L".aicome") == Lines {L"Ordered 3 NPCs to come to you."});
	CHECK(anna.Say(L".aifollow") == Lines {L"Ordered 3 NPCs to follow Anna."});

	const uint npc = FindNpc(anna);
	anna.Target(npc);
	CHECK(anna.Say(L".aidestroy") == Lines {L"Destroyed 1 NPC."});
	CHECK(pub::SpaceObj::ExistsAndAlive(npc) != 0);
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 3);
	anna.Say(L".aidestroy");
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 1);
}

TEST_CASE("NPC Control: pilots have the voice and the look from the settings")
{
	const LoadedPlugin plugin("npc_control",
	    R"({"npcs": {"rogue": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "fc_x_grp", "pilot": "pilot_pirate_ace",
			"voice": "deep", "head": "bald", "body": "tall", "accessory": "hat"}}})");
	const Player anna(L"Anna");
	RunAsAdmin(L"setadmin Anna superadmin");
	anna.Launch();
	anna.Say(L".aicreate 1 rogue");
	Wait(1);

	const auto packets = FakeNetwork::TakePackets(anna.client);
	for (const std::string nickname : {"deep", "bald", "tall", "hat"})
	{
		INFO("nickname: ", nickname);
		CHECK(Contains(packets, nickname));
	}
	anna.Say(L".aidestroy");
}

TEST_CASE("NPC Control: pilots answer when a player hails them")
{
	const LoadedPlugin plugin("npc_control",
	    R"({"npcs": {
			"fighter": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "fc_x_grp", "pilot": "pilot_pirate_ace", "voice": "pilot_f_leg_m01"},
			"freighter": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "fc_x_grp", "pilot": "pilot_pirate_ace", "voice": "pilot_c_leg_m01"},
			"walker": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "fc_x_grp", "pilot": "pilot_pirate_ace", "voice": "walker",
				"hailLines": ["farewell"]},
			"silent": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "fc_x_grp", "pilot": "pilot_pirate_ace", "voice": "walker"}}})");
	const Player anna(L"Anna");
	RunAsAdmin(L"setadmin Anna superadmin");
	anna.Launch();

	const auto create = [&anna](const std::wstring& name) {
		anna.Say(L".aidestroy");
		anna.Say(L".aicreate 1 " + name);
		return FindNpc(anna);
	};
	const auto hail = [&anna](uint npc) {
		Wait(1);
		(void)FakeNetwork::TakePackets(anna.client);
		GetServer().Hail(GetShip(anna), npc, anna.client);
		return FakeNetwork::TakePackets(anna.client);
	};
	const auto setAttitude = [&anna](uint npc, float attitude) {
		int npcReputation = 0;
		int playerReputation = 0;
		pub::SpaceObj::GetRep(npc, npcReputation);
		pub::Player::GetRep(anna.client, playerReputation);
		pub::Reputation::SetAttitude(npcReputation, playerReputation, attitude);
	};

	const uint fighter = create(L"fighter");
	setAttitude(fighter, 0);
	auto answer = hail(fighter);
	CHECK(Contains(answer, "gcs_misc_thisis+"));
	CHECK(Contains(answer, "gcs_refer_faction_fc_x_short"));
	CHECK(Contains(answer, "gcs_fidget_saystatus_damagenone_01-"));
	answer = hail(fighter);
	CHECK(!Contains(answer, "gcs_misc_thisis+"));
	CHECK((Contains(answer, "gcs_phail_blowoff_01-") || Contains(answer, "gcs_phail_blowoff_02-")));
	setAttitude(fighter, -1);
	answer = hail(fighter);
	CHECK((Contains(answer, "gcs_dhail_angry_response_01-") || Contains(answer, "gcs_phail_combatblowoff_01-")));

	const uint freighter = create(L"freighter");
	answer = hail(freighter);
	CHECK(Contains(answer, "gcs_misc_thisis+"));
	CHECK(!Contains(answer, "gcs_fidget_saystatus_damagenone_01-"));

	CHECK(Contains(hail(create(L"walker")), "farewell"));
	CHECK(hail(create(L"silent")).empty());
	anna.Say(L".aidestroy");
}
