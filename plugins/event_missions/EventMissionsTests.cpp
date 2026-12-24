#include "Test.hpp"

constexpr auto SETTINGS = R"({
	"cargoMissions": {"Gold for Manhattan": {"base": "li01_01_base", "item": "commodity_gold", "amount": 5}},
	"npcMissions": {"Rogues in New York": {"system": "li01", "sector": "", "faction": "fc_x_grp", "amount": 2}}
})";

/**
 * @brief Finds in the file of the plugin how far a mission is.
 * @param kind What kind of mission it is.
 * @param mission The name of the mission.
 * @return The number.
 */
static int GetProgress(const std::string& kind, const std::string& mission)
{
	char folder[MAX_PATH];
	GetUserDataPath(folder);
	std::ifstream file(std::string(folder) + "\\EventMissions.json");
	return nlohmann::json::parse(file)[kind].value(mission, 0);
}

TEST_CASE("Event Missions: only ships that players destroy count")
{
	const LoadedPlugin plugin("event_missions", SETTINGS);
	const Player anna(L"Anna");
	anna.Launch();

	pub::SpaceObj::Destroy(CreateNpc("fc_x_grp"), DestroyType::FUSE);
	CHECK(GetProgress("npcMissions", "Rogues in New York") == 0);

	anna.Shoot(CreateNpc("li_n_grp"), 1000);
	CHECK(GetProgress("npcMissions", "Rogues in New York") == 0);

	anna.Shoot(CreateNpc("fc_x_grp"), 1000);
	CHECK(GetProgress("npcMissions", "Rogues in New York") == 1);
}

TEST_CASE("Event Missions: what players sell counts until the mission is completed")
{
	const LoadedPlugin plugin("event_missions", SETTINGS);
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_gold 20");

	CHECK(anna.Sell("commodity_gold", 3) == Lines {L"2 units remaining to complete mission objective"});
	CHECK(anna.Buy("commodity_gold", 1).empty()); // otherwise they could sell the same gold again and again
	CHECK(GetProgress("cargoMissions", "Gold for Manhattan") == 2);
	CHECK(anna.Sell("commodity_gold", 9) == Lines {L"Mission objective completed"});
	CHECK(GetProgress("cargoMissions", "Gold for Manhattan") == 5);
	CHECK(anna.Buy("commodity_gold", 1).empty());
	CHECK(GetProgress("cargoMissions", "Gold for Manhattan") == 5);
}
