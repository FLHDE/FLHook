#include "Test.hpp"

constexpr auto SETTINGS = R"({
	"cargoMissions": {"Gold for Manhattan": {"base": "li01_01_base", "item": "commodity_gold", "amount": 5}},
	"npcMissions": {"Rogues in New York": {"system": "li01", "sector": "", "faction": "fc_x_grp", "amount": 2}}
})";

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
