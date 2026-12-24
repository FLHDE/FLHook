#include "Test.hpp"

TEST_CASE("Startup Solars: formations appear with their NPCs")
{
	const LoadedPlugin npcs(
	    "npc_control", R"({"npcs": {"guard": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "li_n_grp", "pilot": "pilot_pirate_ace"}}})");
	const LoadedPlugin solars("solar_control",
	    R"({"solars": {"station": {"archetype": "largestation1", "faction": "li_n_grp", "nameId": 1, "base": "li01_03_base"}}, "formations": {"base": [{"solar": "station"}]}})");
	const LoadedPlugin plugin("startup_solars",
	    R"({"families": [{"name": "Bases", "formations": [{"formation": "base", "npcs": {"guard": 2}}], "locations": [{"system": "li01"}, {"system": "li02"}],
			"chance": 100, "count": 5}]})");
	const int stations = CountObjects(CObject::CSOLAR_OBJECT);
	const int ships = CountObjects(CObject::CSHIP_OBJECT);

	CallPluginsAfter(HookedCall::IServerImpl__Startup, SStartupInfo {});
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	CHECK(CountObjects(CObject::CSOLAR_OBJECT) == stations + 2); // there are only two places
	CHECK(CountObjects(CObject::CSHIP_OBJECT) == ships + 4);
	RunAsAdmin(L"solardestroy");
	RunAsAdmin(L"aidestroy");
}

TEST_CASE("Startup Solars: the console tells if other plugins are missing")
{
	const LoadedPlugin plugin("startup_solars");
	(void)TakeConsole();
	CallPluginsAfter(HookedCall::IServerImpl__Startup, SStartupInfo {});
	const auto console = TakeConsole();
	REQUIRE(console.size() == 1);
	CHECK(console[0].ends_with("Startup Solars can't create anything, because it needs the plugins Solar Control and NPC Control."));
	const Player anna(L"Anna");
}
