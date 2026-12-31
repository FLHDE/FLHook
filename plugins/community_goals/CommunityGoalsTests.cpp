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

TEST_CASE("Community Goals: /goals shows how far they are")
{
	const LoadedPlugin plugin("community_goals", R"({
		"cargoGoals": {
			"Even more gold": {"base": "li01_01_base", "item": "commodity_gold", "amount": 4000},
			"K\u00F6ln": {"base": "li01_01_base", "item": "commodity_gold", "amount": 3},
			"Example": {}
		},
		"npcGoals": {
			"Rogues": {"system": "li01", "sector": "", "faction": "fc_x_grp", "amount": 2},
			"Sector": {"system": "li01", "sector": "D-6", "faction": "fc_x_grp", "amount": 2}
		}
	})");
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_gold 20");
	anna.Sell("commodity_gold", 7);
	CHECK(anna.Say(L"/goals") ==
	    Lines {
	        L"Even more gold: 7 of " + ToMoneyStr(4000) + L". Sell Gold at Planet Manhattan.",
	        L"K\u00F6ln: reached",
	        L"Rogues: 0 of 2. Destroy ships belonging to Xenos in New York.",
	        L"Sector: 0 of 2. Destroy ships belonging to Xenos in New York, sector D-6.",
	    });

	plugin.ChangeSettings("{}");
	CHECK(anna.Say(L"/goals") == Lines {L"There are no community goals at the moment."});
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

TEST_CASE("Community Goals: a purchase that is refused does not count")
{
	constexpr auto GOAL = R"({"cargoGoals": {"A lot of gold": {"base": "li01_01_base", "item": "commodity_gold", "amount": 100}}, "npcGoals": {}})";
	constexpr auto RESTRICTIONS = R"({"unbuyableItems": ["commodity_gold"], "itemMessage": "No item for you"})";
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_gold 20");
	const auto sellAndBuy = [&anna] {
		anna.Sell("commodity_gold", 3);
		const int before = GetProgress("cargoGoals", "A lot of gold");
		CHECK(before >= 3);
		CHECK(anna.Buy("commodity_gold", 1) == Lines {L"No item for you"});
		CHECK(GetProgress("cargoGoals", "A lot of gold") == before);
	};

	// The plugins are called in the order in which they were loaded
	SUBCASE("if the plugin that refuses it is called first")
	{
		const LoadedPlugin restrictions("purchase_restrictions", RESTRICTIONS);
		const LoadedPlugin plugin("community_goals", GOAL);
		sellAndBuy();
	}
	SUBCASE("if the plugin that refuses it is called last")
	{
		const LoadedPlugin plugin("community_goals", GOAL);
		const LoadedPlugin restrictions("purchase_restrictions", RESTRICTIONS);
		sellAndBuy();
	}
}
