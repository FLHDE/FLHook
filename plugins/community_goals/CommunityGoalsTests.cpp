#include "Test.hpp"

constexpr auto SETTINGS = R"({
	"cargoGoals": {"Gold for Manhattan": {"base": "li01_01_base", "item": "commodity_gold", "amount": 5}},
	"npcGoals": {"Rogues in New York": {"system": "li01", "sector": "", "faction": "fc_x_grp", "amount": 2}}
})";

/**
 * @brief Finds in the file of the plugin how far a goal is.
 * @param kind What kind of goal it is.
 * @param goal The name of the goal.
 * @return The number.
 */
static int GetProgress(const std::string& kind, const std::string& goal)
{
	char folder[MAX_PATH];
	GetUserDataPath(folder);
	std::ifstream file(std::string(folder) + "\\CommunityGoals.json");
	return nlohmann::json::parse(file)[kind].value(goal, 0);
}

TEST_CASE("Community Goals: only ships that players destroy count")
{
	const LoadedPlugin plugin("community_goals", SETTINGS);
	const Player anna(L"Anna");
	anna.Launch();

	pub::SpaceObj::Destroy(CreateNpc("fc_x_grp"), DestroyType::FUSE);
	CHECK(GetProgress("npcGoals", "Rogues in New York") == 0);

	anna.Shoot(CreateNpc("li_n_grp"), 1000);
	CHECK(GetProgress("npcGoals", "Rogues in New York") == 0);

	anna.Shoot(CreateNpc("fc_x_grp"), 1000);
	CHECK(GetProgress("npcGoals", "Rogues in New York") == 1);
}

TEST_CASE("Community Goals: what players sell counts until the goal is reached")
{
	const LoadedPlugin plugin("community_goals", SETTINGS);
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_gold 20");

	CHECK(anna.Sell("commodity_gold", 3) == Lines {L"The community goal needs 2 more."});
	CHECK(anna.Buy("commodity_gold", 1).empty()); // otherwise they could sell the same gold again and again
	CHECK(GetProgress("cargoGoals", "Gold for Manhattan") == 2);
	CHECK(anna.Sell("commodity_gold", 9) == Lines {L"The community goal is reached."});
	CHECK(GetProgress("cargoGoals", "Gold for Manhattan") == 5);
	CHECK(anna.Buy("commodity_gold", 1).empty());
	CHECK(GetProgress("cargoGoals", "Gold for Manhattan") == 5);
}
