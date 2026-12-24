#include "Test.hpp"

constexpr auto SOLARS = R"("solars": {"station": {"archetype": "largestation1", "faction": "li_n_grp", "nameId": 1, "base": "li01_03_base"}})";

/**
 * @brief Counts the solars in all systems.
 * @return The number.
 */
static int CountSolars()
{
	return CountObjects(CObject::CSOLAR_OBJECT);
}

TEST_CASE("Solar Control: solars appear once after the start of the server")
{
	const std::string settings = std::string("{") + SOLARS + R"(, "startupSolars": [{"solar": "station", "system": "li01", "chance": 100}]})";
	const LoadedPlugin plugin("solar_control", settings);
	const int before = CountSolars();
	{
		const Player anna(L"Anna");
		CHECK(CountSolars() == before); // the plugin was loaded later
	}

	CallPluginsAfter(HookedCall::IServerImpl__Startup, SStartupInfo {});
	const Player anna(L"Anna");
	CHECK(CountSolars() == before + 1);
	const Player bob(L"Bob");
	CHECK(plugin.ChangeSettings(settings) == Lines {L"Solar Control has read its settings again."});
	const Player cleo(L"Cleo");
	CHECK(CountSolars() == before + 1);

	CHECK(RunAsAdmin(L"solardestroy") == Lines {L"Done."});
	CHECK(CountSolars() == before);
}

TEST_CASE("Solar Control: admins can create solars and formations")
{
	const LoadedPlugin plugin("solar_control",
	    std::string("{") + SOLARS + R"(, "formations": {"pair": [{"solar": "station"}, {"solar": "station", "position": {"x": 0, "y": 0, "z": 5000}}]}})");
	const Player anna(L"Anna");
	RunAsAdmin(L"setadmin Anna superadmin");
	anna.Launch();
	const int before = CountSolars();

	CHECK(anna.Say(L".solarcreate 2 station") == Lines {L"Done."});
	CHECK(CountSolars() == before + 2);
	CHECK(anna.Say(L".solarformationcreate pair") == Lines {L"Done."});
	CHECK(CountSolars() == before + 4);
	CHECK(anna.Say(L".solarcreate 1 nothing") == Lines {L"There is no solar nothing in the settings."});
	anna.Say(L".solardestroy");
	CHECK(CountSolars() == before);
}

TEST_CASE("Solar Control: players leave some bases from another one")
{
	const LoadedPlugin plugin("solar_control", R"({"baseRedirects": {"li01_01_base": "li01_02_base"}})");
	const Player anna(L"Anna");
	SUBCASE("at once")
	{
	}
	SUBCASE("after they were in the list of characters")
	{
		anna.GoToCharacterList();
		anna.Select(L"Anna");
		(void)anna.Read();
	}
	anna.Launch();
	CHECK(anna.Read() == Lines {L"Redirecting undock. Please launch again."});
	anna.Land("li01_02_base");
	anna.Launch();
	CHECK(anna.Read().empty());
	CHECK(GetShip(anna) != 0);
}

TEST_CASE("Startup Solars: formations appear with their NPCs")
{
	const LoadedPlugin npcs(
	    "npc_control", R"({"npcs": {"guard": {"ship": "ge_fighter", "loadout": "MP_ge_fighter", "faction": "li_n_grp", "pilot": "pilot_pirate_ace"}}})");
	const LoadedPlugin solars("solar_control", std::string("{") + SOLARS + R"(, "formations": {"base": [{"solar": "station"}]}})");
	const LoadedPlugin plugin("startup_solars",
	    R"({"families": [{"name": "Bases", "formations": [{"formation": "base", "npcs": {"guard": 2}}], "locations": [{"system": "li01"}, {"system": "li02"}],
			"chance": 100, "count": 5}]})");
	const int stations = CountSolars();
	const int ships = CountObjects(CObject::CSHIP_OBJECT);

	CallPluginsAfter(HookedCall::IServerImpl__Startup, SStartupInfo {});
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	CHECK(CountSolars() == stations + 2); // there are only two places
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
