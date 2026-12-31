#include "Test.hpp"
#include "ShipCustomization.hpp"

using Plugins::ShipCustomization::ShipCustomizationCommunicator;

TEST_CASE("Ship Customization: players can change the lights")
{
	const LoadedPlugin plugin("ship_customization", R"({"lights": {"cost": 100, "options": []}})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/lights") == Lines {L"1 = Small White", L"2 = Small White"});
	CHECK(anna.Say(L"/lights options") == Lines {L"Lights (page 1 of 1):", L"Small Red", L"Small White", L"Changing a light costs 100 credits."});

	CHECK(anna.Say(L"/lights change 1 Purple") == Lines {L"There is no light Purple. Type /lights options to see them all."});
	CHECK(anna.Say(L"/lights change 3 small red") == Lines {L"Your ship only has the lights 1 to 2."});
	CHECK(anna.Say(L"/lights change 2-2 Small Red") == Lines {L"The lights are changed. Log out for this to take effect."});
	CHECK(GetCash(anna) == 900);
	CHECK(anna.Say(L"/lights") == Lines {L"1 = Small White", L"2 = Small Red"});
	anna.Say(L"/lights change all SmallRed");
	CHECK(GetCash(anna) == 700);
	CHECK(anna.Say(L"/lights") == Lines {L"1 = Small Red", L"2 = Small Red"});
}

TEST_CASE("Ship Customization: players can change the engine to another one of its group")
{
	const LoadedPlugin plugin("ship_customization",
	    R"({"engines": {"cost": 600, "groups": {"Fighters": ["engine", "engine_red", "engine_blue", "not_in_the_game"], "Freighters": ["power"]}}})");
	Player anna(L"Anna");
	const Lines engines = {L"Your ship has this engine: Engine. You can change it to:",
	    L"1 = Red Engine",
	    L"2 = Blue Engine",
	    L"Type /engine change and a number to change it. This costs 600 credits."};
	CHECK(anna.Say(L"/engine") == engines);
	CHECK(anna.Say(L"/engine change 3") == Lines {L"There is no number 3 in the list. Type /engine to see it."});
	CHECK(anna.Say(L"/engine change 2") == Lines {L"Your ship now has this engine: Blue Engine. Log out for this to take effect."});
	CHECK(GetCash(anna) == 400);
	CHECK(anna.Say(L"/engine change 1") == Lines {L"This costs 600 credits, but you only have 400."});

	anna.Leave();
	anna.ComeBack();
	anna.Select(L"Anna");
	(void)anna.Read();
	CHECK(anna.Say(L"/engine").front() == L"Your ship has this engine: Blue Engine. You can change it to:");

	anna.Launch();
	CHECK(anna.Say(L"/engine change 1") == Lines {L"You have to be docked at a base."});
}

TEST_CASE("Ship Customization: an engine that is not offered can be replaced, but not chosen")
{
	const LoadedPlugin plugin(
	    "ship_customization", R"({"engines": {"groups": {"Fighters": ["engine", "engine_red", "engine_blue"]}, "notOffered": ["engine", "engine_blue"]}})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/engine") ==
	    Lines {L"Your ship has this engine: Engine. You can change it to:", L"1 = Red Engine", L"Type /engine change and a number to change it."});
	CHECK(anna.Say(L"/engine change 2") == Lines {L"There is no number 2 in the list. Type /engine to see it."});
	CHECK(anna.Say(L"/engine change 1") == Lines {L"Your ship now has this engine: Red Engine. Log out for this to take effect."});
	CHECK(anna.Say(L"/engine") == Lines {L"The engine of your ship can't be changed."}); // there is no other one to choose
}

TEST_CASE("Ship Customization: other plugins can ask what players can change")
{
	const auto find = [] {
		return static_cast<ShipCustomizationCommunicator*>(PluginCommunicator::ImportPluginCommunicator(ShipCustomizationCommunicator::pluginName));
	};
	CHECK_FALSE(find());

	const LoadedPlugin plugin("ship_customization",
	    R"({"bases": ["li01_01_base"], "lights": {"cost": 100, "options": ["SmallRed"]}, "engines": {"cost": 600,
	        "groups": {"Fighters": ["engine", "engine_red", "engine_blue", "not_in_the_game"], "Freighters": ["power"]}, "notOffered": ["engine"]}})");
	const auto* ships = find();
	REQUIRE(ships);
	const uint engine = CreateID("engine");
	const uint red = CreateID("engine_red");
	const uint blue = CreateID("engine_blue");
	const uint power = CreateID("power");

	CHECK(ships->IsAllowedAt(CreateID("li01_01_base")));
	CHECK_FALSE(ships->IsAllowedAt(CreateID("li01_02_base")));
	CHECK(ships->GetLights() == std::vector<uint> {CreateID("SmallRed")});
	CHECK(ships->GetLightCost() == 100);

	CHECK(ships->GetEngines() == std::vector {red, blue, power});
	CHECK(ships->GetEngineGroup(engine) == "Fighters");
	CHECK(ships->GetEngineGroup(power) == "Freighters");
	CHECK(ships->GetEngineGroup(CreateID("SmallRed")).empty());
	CHECK(ships->GetEngineOptions(engine) == std::vector {red, blue});
	CHECK(ships->GetEngineOptions(red) == std::vector {blue});
	CHECK(ships->GetEngineOptions(power).empty());
	CHECK(ships->GetEngineOptions(CreateID("SmallRed")).empty());
	CHECK(ships->GetEngineCost() == 600);

	plugin.ChangeSettings("{}");
	CHECK(ships->IsAllowedAt(CreateID("li01_02_base")));
	CHECK(ships->GetEngineCost() == 0);
}

TEST_CASE("Ship Customization: ships can only be changed at the bases in the settings")
{
	const LoadedPlugin plugin("ship_customization", R"({"bases": ["li01_02_base"]})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/lights change all SmallRed") == Lines {L"You can't change your ship at this base."});
	CHECK(anna.Say(L"/engine") == Lines {L"The engine of your ship can't be changed."}); // it is not in the default groups
}
