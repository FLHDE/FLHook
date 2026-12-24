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

/**
 * @brief Counts the ships that are in space. Those that were destroyed exist for a while longer.
 * @return The number.
 */
static int CountShips()
{
	int ships = 0;
	for (const auto* object = CObject::FindFirst(CObject::CSHIP_OBJECT); object; object = CObject::FindNext())
	{
		if (pub::SpaceObj::ExistsAndAlive(static_cast<const CSimple*>(object)->get_id()) == 0)
			ships++;
	}
	return ships;
}

TEST_CASE("NPC Control: new settings are used at once")
{
	const LoadedPlugin plugin("npc_control", R"({"npcs": {)" + DescribeNpc("rogue") + "}}");
	const Player anna(L"Anna");
	RunAsAdmin(L"setadmin Anna superadmin");
	anna.Launch();
	const int before = CountShips();

	CHECK(anna.Say(L".npclist") == Lines {L"Available NPCs: 1", L"|rogue"});
	CHECK(anna.Say(L".aicreate 2 rogue") == Lines {L"Done."});
	CHECK(CountShips() == before + 2);

	CHECK(plugin.ChangeSettings(R"({"npcs": {)" + DescribeNpc("outcast") + "}}") == Lines {L"NPC Control has read its settings again."});
	CHECK(anna.Say(L".npclist") == Lines {L"Available NPCs: 1", L"|outcast"});

	// It still knows the ones from before
	CHECK(anna.Say(L".aidestroy") == Lines {L"Done."});
	CHECK(CountShips() == before);
}

TEST_CASE("NPC Control: NPCs that appear when the server starts do not appear again later")
{
	const std::string settings = R"({"npcs": {)" + DescribeNpc("rogue") +
	    R"(}, "startupNpcs": [{"npc": "rogue", "system": "li01", "position": {"x": 0, "y": 0, "z": 0}, "chance": 100}]})";
	const LoadedPlugin plugin("npc_control", settings);
	const int before = CountShips();

	CallPluginsAfter(HookedCall::IServerImpl__Startup, SStartupInfo {});
	CHECK(CountShips() == before + 1);
	plugin.ChangeSettings(settings);
	CHECK(CountShips() == before + 1);

	RunAsAdmin(L"aidestroy");
	CHECK(CountShips() == before);
}
