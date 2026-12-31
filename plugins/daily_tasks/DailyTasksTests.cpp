#include "Test.hpp"

TEST_CASE("Daily Tasks: players are rewarded for what they buy")
{
	const LoadedPlugin plugin("daily_tasks", R"({"tasksPerDay": 1, "goodsToBuy": {"commodity_gold": {"minimum": 3, "maximum": 3}}, "goodsToSell": {},
		"npcsToKill": {}, "playersToKill": {"minimum": 0, "maximum": 0}, "creditsReward": {"minimum": 500, "maximum": 500}, "itemRewards": {}})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/tasks") == Lines {L"Your daily tasks:", L"Buy 3 units of Gold. | Expires in 24 hours | 3/3 remaining."});

	CHECK(anna.Buy("commodity_gold", 1).empty());
	CHECK(anna.Say(L"/tasks").back() == L"Buy 3 units of Gold. | Expires in 24 hours | 2/3 remaining.");

	const auto before = Hk::Player::GetCash(anna.client).value();
	CHECK(anna.Buy("commodity_gold", 2) == Lines {L"You have completed Buy 3 units of Gold.", L"Task completed! You have been awarded 500 credits."});
	CHECK(Hk::Player::GetCash(anna.client).value() == before + 500);
	CHECK(anna.Say(L"/tasks").back() == L"Buy 3 units of Gold. | Completed");
	CHECK(anna.Say(L"/tasks reset") == Lines {L"You have already completed one of your tasks, so you can't get other ones."});
}

TEST_CASE("Daily Tasks: a purchase that is refused does not count")
{
	const LoadedPlugin plugin("daily_tasks", R"({"tasksPerDay": 1, "goodsToBuy": {"commodity_gold": {"minimum": 1, "maximum": 1}}, "goodsToSell": {},
		"npcsToKill": {}, "playersToKill": {"minimum": 0, "maximum": 0}, "creditsReward": {"minimum": 500, "maximum": 500}, "itemRewards": {}})");
	const LoadedPlugin restrictions("purchase_restrictions", R"({"unbuyableItems": ["commodity_gold"], "itemMessage": "No item for you"})");
	const Player anna(L"Anna");
	CHECK(anna.Buy("commodity_gold", 1) == Lines {L"No item for you"});
	CHECK(anna.Say(L"/tasks").back() == L"Buy 1 units of Gold. | Expires in 24 hours | 1/1 remaining.");
	CHECK(GetCash(anna) == 1000);

	restrictions.ChangeSettings("{}");
	CHECK(anna.Buy("commodity_gold", 1) == Lines {L"You have completed Buy 1 units of Gold.", L"Task completed! You have been awarded 500 credits."});
	CHECK(GetCash(anna) == 1500);
}

TEST_CASE("Daily Tasks: players get credits for a reward that does not fit into their cargo hold")
{
	const LoadedPlugin plugin("daily_tasks", R"({"tasksPerDay": 1, "goodsToBuy": {"commodity_gold": {"minimum": 1, "maximum": 1}}, "goodsToSell": {},
		"npcsToKill": {}, "playersToKill": {"minimum": 0, "maximum": 0}, "creditsReward": {"minimum": 500, "maximum": 500},
		"itemRewards": {"commodity_diamonds": {"minimum": 60, "maximum": 60}}})");
	const Player anna(L"Anna");
	// Next to the gold, only 49 of them fit into the ship. The others are 20 credits each.
	const auto answer = anna.Buy("commodity_gold", 1);
	CHECK(answer.back() == L"Task completed! You have been awarded 720 credits and 49 units of Diamonds.");
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_diamonds")) == 49);
}

TEST_CASE("Daily Tasks: players can get other tasks once a day")
{
	const LoadedPlugin plugin("daily_tasks", R"({"tasksPerDay": 2, "goodsToBuy": {}, "goodsToSell": {}, "npcsToKill": {},
		"playersToKill": {"minimum": 1, "maximum": 3}, "resetHour": 12})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/tasks reset").size() == 3);
	CHECK(anna.Say(L"/tasks reset") == Lines {L"You have already got other tasks today. You can do this again after 12:00 UTC."});
}

TEST_CASE("Daily Tasks: players get a different kind for each task")
{
	const Player anna(L"Anna");
	for (int i = 0; i < 10; i++)
	{
		const LoadedPlugin plugin("daily_tasks", R"({"tasksPerDay": 4, "goodsToBuy": {"commodity_gold": {"minimum": 3, "maximum": 3}},
			"goodsToSell": {"commodity_food": {"minimum": 2, "maximum": 2}}, "basesToSellAt": ["li01_01_base"],
			"npcsToKill": {"li_n_grp": {"minimum": 5, "maximum": 5}}, "playersToKill": {"minimum": 1, "maximum": 1}})");
		const auto answer = anna.Say(L"/tasks reset");
		REQUIRE(answer.size() == 5);
		CHECK(std::set(answer.begin() + 1, answer.end()).size() == 4);
	}
}

TEST_CASE("Daily Tasks: players are told about their tasks once a day with each character")
{
	constexpr auto SETTINGS = R"({"tasksPerDay": 1, "goodsToBuy": {"commodity_gold": {"minimum": 1, "maximum": 1}}, "goodsToSell": {}, "npcsToKill": {}})";
	const Player anna(L"Anna");
	const auto isTold = [&anna](const wchar_t* character) {
		anna.GoToCharacterList();
		(void)anna.Read();
		anna.Select(character);
		return std::ranges::count(anna.Read(), L"You have new daily tasks. Type /tasks to see them.") == 1;
	};
	anna.GoToCharacterList();
	anna.CreateCharacter(L"Anna2");
	{
		const LoadedPlugin plugin("daily_tasks", SETTINGS);
		REQUIRE(anna.Say(L"/tasks reset").size() == 2);
		CHECK(isTold(L"Anna"));
		CHECK_FALSE(isTold(L"Anna"));
		CHECK(isTold(L"Anna2"));
		CHECK_FALSE(isTold(L"Anna"));
	}
	{
		// The server has started again. A respawn is no login.
		const LoadedPlugin plugin("daily_tasks", SETTINGS);
		anna.Launch();
		DestroyShip(anna, DamageCause::Collision);
		CHECK_FALSE(isTold(L"Anna"));
		CHECK(isTold(L"Anna"));

		anna.Buy("commodity_gold", 1);
		CHECK_FALSE(isTold(L"Anna2")); // nothing is left to do
	}
	{
		const LoadedPlugin plugin("daily_tasks", R"({"showOnLogin": false})");
		REQUIRE(anna.Say(L"/tasks").size() > 1);
		CHECK_FALSE(isTold(L"Anna"));
	}
}

TEST_CASE("Daily Tasks: a new day starts at the hour in the settings, not only when the timer runs")
{
	constexpr uint HOUR = 3600;
	const Player anna(L"Anna");
	SkipTime(HOUR + 37 * 60 - Hk::Time::GetUnixSeconds() % HOUR); // it is 11:37, for example
	const uint nextHour = (Hk::Time::GetUnixSeconds() / HOUR + 1) % 24;
	const LoadedPlugin plugin("daily_tasks",
	    std::format(R"({{"tasksPerDay": 1, "goodsToBuy": {{}}, "goodsToSell": {{}}, "npcsToKill": {{}},
		"playersToKill": {{"minimum": 1, "maximum": 3}}, "resetHour": {}}})",
	        nextHour));

	const auto canReset = [&anna] {
		return anna.Say(L"/tasks reset").front() == L"Your daily tasks:";
	};
	const auto isTold = [&anna] {
		anna.GoToCharacterList();
		(void)anna.Read();
		anna.Select(L"Anna");
		return std::ranges::count(anna.Read(), L"You have new daily tasks. Type /tasks to see them.") == 1;
	};
	CHECK(canReset());
	CHECK_FALSE(canReset());
	CHECK(isTold());
	CHECK_FALSE(isTold());

	SkipTime(24 * 60); // 12:01
	CHECK(canReset());
	CHECK_FALSE(canReset());
	CHECK(isTold());
	CHECK_FALSE(isTold());

	SkipTime(37 * 60); // 12:38, and the timer runs
	CHECK_FALSE(canReset());
	CHECK_FALSE(isTold());
}
