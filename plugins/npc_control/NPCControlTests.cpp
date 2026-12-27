#include "Test.hpp"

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

	uint npc = 0;
	for (const auto* object = CObject::FindFirst(CObject::CSHIP_OBJECT); object; object = CObject::FindNext())
	{
		if (const uint ship = static_cast<const CSimple*>(object)->get_id(); ship != GetShip(anna) && pub::SpaceObj::ExistsAndAlive(ship) == 0)
			npc = ship;
	}
	anna.Target(npc);
	CHECK(anna.Say(L".aidestroy") == Lines {L"Destroyed 1 NPC."});
	CHECK(pub::SpaceObj::ExistsAndAlive(npc) != 0);
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 3);
	anna.Say(L".aidestroy");
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == before + 1);
}
