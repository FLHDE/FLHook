#include "Test.hpp"

TEST_CASE("Arena: players can go there and come back")
{
	const LoadedPlugin plugin("arena", R"({"command": "fight", "base": "li03_01_base"})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/return") == Lines {L"You did not come here with /arena."});

	RunAsAdmin(L"addcargo Anna commodity_gold 1");
	CHECK(anna.Say(L"/fight") == Lines {L"You can't take commodities with you. Sell them first."});
	Hk::Player::TakeCargo(anna.client, CreateID("commodity_gold"), 1);
	CHECK(anna.Say(L"/fight") == Lines {L"You get to the arena when you undock."});
	anna.Launch();
	CHECK(GetShip(anna) == 0);
	anna.Land("li03_01_base");
	CHECK(Hk::Player::GetSystem(anna.client).value() == CreateID("li03"));

	CHECK(anna.Say(L"/fight") == Lines {L"You can't go to the arena from this system."});
	CHECK(anna.Say(L"/return") == Lines {L"You get back to where you were when you undock."});
	anna.Launch();
	anna.Land("li01_01_base");
	CHECK(Hk::Player::GetCurrentBase(anna.client).value() == CreateID("li01_01_base"));
	CHECK(anna.Say(L"/return") == Lines {L"You did not come here with /arena."});
}

TEST_CASE("Arena: players can try to return again if it does not work")
{
	const LoadedPlugin plugin("arena", R"({"base": "li03_01_base"})");
	const Player anna(L"Anna");
	anna.Say(L"/arena");
	anna.Launch();
	anna.Land("li03_01_base");

	auto& forbidden = FLHookConfig::Get()->general.noBeamBasesHashed;
	forbidden.push_back(CreateID("li01_01_base"));
	anna.Say(L"/return");
	anna.Launch();
	forbidden.pop_back();
	CHECK(anna.Read() == Lines {L"There is no such base."});
	CHECK(GetShip(anna) != 0);
	RunAsAdmin(L"beam Anna li03_01_base");
	anna.Land("li03_01_base");
	CHECK(anna.Say(L"/return") == Lines {L"You get back to where you were when you undock."});
}

TEST_CASE("Arena: some systems have no way to it")
{
	const LoadedPlugin plugin("arena", R"({"base": "li03_01_base", "blockedSystems": ["li01"]})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/arena") == Lines {L"You can't go to the arena from this system."});
}
