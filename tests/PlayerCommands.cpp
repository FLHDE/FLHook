#include "Test.hpp"

TEST_CASE("Players can read what others write")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(anna.Say(L"Hello") == Lines {L"Anna: Hello"});
	CHECK(bob.Read() == Lines {L"Anna: Hello"});
}

TEST_CASE("Help only lists commands that a player can type")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");

	const Lines help = anna.Say(L"/help");
	CHECK(help.size() > 5);
	for (const auto& line : help)
		CHECK(line.find(L"/<") == std::wstring::npos);
}

TEST_CASE("Commands can be switched off")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/help time") == Lines {L"/time", L"Shows the time of the server."});
	CHECK_FALSE(anna.Say(L"/5").empty());

	auto& disabled = FLHookConfig::i()->general.disabledCommands;
	disabled = {L"/time", L"SetMsg", L"/set"};
	const auto isUnknown = [&anna](const std::wstring& text) {
		return anna.Say(text).front().starts_with(L"There is no command /");
	};
	CHECK(isUnknown(L"/time"));
	CHECK(isUnknown(L"/setmsg 5 Hello"));
	CHECK(isUnknown(L"/5"));
	CHECK(isUnknown(L"/set diemsg all"));
	CHECK(isUnknown(L"/help time"));
	CHECK_FALSE(anna.Say(L"/id").empty());
	disabled.clear();
}

TEST_CASE("Mistyped commands are not shown to the others")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(anna.Say(L"/hlep me") == Lines {L"There is no command /hlep. Type /help to see all commands."});
	CHECK(anna.Say(L".kick Bob") == Lines {L"There is no command .kick. Type /help to see all commands."}); // she is no admin
	CHECK(bob.Read().empty());

	CHECK(anna.Say(L"...") == Lines {L"Anna: ..."});
	CHECK(bob.Read() == Lines {L"Anna: ..."});
}

TEST_CASE("Players can ignore others")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");

	CHECK(anna.Say(L"/ignore Bob") == Lines {L"You now ignore Bob."});
	CHECK(anna.Say(L"/ignore tag [LN] private") == Lines {L"You now ignore everyone with [LN] in their name (only private messages)."});
	const Lines list = {
	    L"You ignore:", L"1 = Bob", L"2 = everyone with [LN] in their name (only private messages)", L"Type /unignore and a number to read them again."};
	CHECK(anna.Say(L"/ignore") == list);
	bob.Say(L"Hello");
	CHECK(anna.Read().empty());

	CHECK(anna.Say(L"/unignore 1") == Lines {L"You no longer ignore Bob."});
	bob.Say(L"Hello");
	CHECK(anna.Read() == Lines {L"Bob: Hello"});
	CHECK(anna.Say(L"/unignore 2") == Lines {L"There is no number 2 in your list. Type /ignore to see it."});
}

TEST_CASE("Players can give credits to others")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	RunAsAdmin(L"setcash Anna 2000000");

	CHECK(anna.Say(L"/givecash Bob 1.5m") == Lines {L"You have given 1,500,000 credits to Bob."});
	CHECK(bob.Read() == Lines {L"Anna has given you 1,500,000 credits."});
	CHECK(Hk::Player::GetCash(anna.client).value() == 500000);
	CHECK(Hk::Player::GetCash(bob.client).value() == 1501000);

	anna.Say(L"/givecash Bob 500001");
	CHECK(Hk::Player::GetCash(anna.client).value() == 500000);

	RunAsAdmin(L"setcash Bob 999999999");
	CHECK(anna.Say(L"/givecash Bob 1") == Lines {L"That is more than a character can have. You still have your credits."});
	CHECK(Hk::Player::GetCash(anna.client).value() == 500000);
	CHECK(Hk::Player::GetCash(bob.client).value() == 999999999);
}

TEST_CASE("Bank: credits stay in the bank if the character can't have that many")
{
	const LoadedPlugin plugin("bank");
	const Player anna(L"Anna");
	RunAsAdmin(L"setcash Anna 999999999");
	CHECK(anna.Say(L"/bank deposit 1000") == Lines {L"Deposited 1,000 credits. Your bank now has 1,000."});
	RunAsAdmin(L"addcash Anna 500");
	CHECK(anna.Say(L"/bank withdraw 1000") == Lines {L"That is more than a character can have."});
	CHECK(anna.Say(L"/bank withdraw 500") == Lines {L"Withdrew 500 credits. Your bank now has 500."});
}

TEST_CASE("Chat: players can save messages")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");

	CHECK(anna.Say(L"/setmsg 5 Hello there").front() == L"Saved. Type /5 to send it.");
	CHECK(anna.Say(L"/setmsg") == Lines {L"/5 Hello there"});
	CHECK(anna.Say(L"/5") == Lines {L"Anna: Hello there"});
}

TEST_CASE("Chat: private messages arrive, and can be answered")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const Player cleo(L"Cleo");
	(void)anna.Read();

	anna.Say(L"/pm Bob Hello");
	CHECK(bob.Read() == Lines {L"Anna: Hello"});
	bob.Say(L"/r Hi");
	CHECK(anna.Read() == Lines {L"Bob: Hi"});
	CHECK(anna.Say(L"/r") == Lines {L"The last private message is from Bob."});
	CHECK(cleo.Say(L"/r") == Lines {L"Nobody who is online has sent you a private message."});
	CHECK(cleo.Read().empty());
}

TEST_CASE("Chat: players who are offline get private messages as mail")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	bob.Leave();

	CHECK(anna.Say(L"/pm Bob Hello") == Lines {L"Bob is not online, and gets the message as mail."});
	CHECK(anna.Say(L"/mail") == Lines {L"You have no mail."});

	bob.ComeBack();
	bob.Select(L"Bob");
	(void)bob.Read();
	const auto mail = bob.Say(L"/mail");
	REQUIRE(mail.size() == 2);
	CHECK(mail[0].find(L" = Private Message from Anna, ") != std::wstring::npos);
	CHECK(mail[0].ends_with(L" (unread)"));
	const auto number = mail[0].substr(0, mail[0].find(L' '));

	CHECK(bob.Say(L"/mail read " + number).back() == L"Hello");
	CHECK(bob.Say(L"/mail unread") == Lines {L"You have no unread mail."});
	CHECK(anna.Say(L"/mail read " + number) == Lines {L"You have no mail with this number."}); // it is not hers
	CHECK(anna.Say(L"/mail delete " + number) == Lines {L"You have no mail with this number."});
	CHECK(bob.Say(L"/mail delete read") == Lines {L"1 mail deleted."});
	CHECK(bob.Say(L"/mail") == Lines {L"You have no mail."});
}

TEST_CASE("Depot: players can store cargo and get it back")
{
	const LoadedPlugin plugin("depot");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/depot store") == Lines {L"You have nothing that you could store."});

	RunAsAdmin(L"addcargo Anna commodity_gold 3");
	CHECK(anna.Say(L"/depot store") == Lines {L"1 = 3 x Gold", L"Type /depot store and a number to store something."});
	CHECK(anna.Say(L"/depot store 1 4") == Lines {L"You only have 3 of this."});
	CHECK(anna.Say(L"/depot store 1 2") == Lines {L"Stored 2. The depot now has 2 of this."});
	CHECK(anna.Say(L"/depot") == Lines {L"1 = 2 x Gold", L"Type /depot withdraw and a number to get something."});
	CHECK(anna.Say(L"/depot all") == Lines {L"Planet Manhattan: 1 kind of item"});

	CHECK(anna.Say(L"/depot withdraw 2") == Lines {L"There is no number 2 in the list. Type /depot to see it."});
	CHECK(anna.Say(L"/depot withdraw 1 5") == Lines {L"Withdrew 2 x Gold."});
	CHECK(anna.Say(L"/depot store").front() == L"1 = 3 x Gold");
	CHECK(anna.Say(L"/depot all") == Lines {L"You have nothing in the depots."});
}

TEST_CASE("Chat: answers don't reach a player who has chosen another character since then")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Say(L"/pm Anna Hello");

	bob.GoToCharacterList();
	CHECK(anna.Say(L"/r Hi") == Lines {L"Nobody who is online has sent you a private message."});
}

TEST_CASE("Chat: players who swear are warned twice")
{
	const LoadedPlugin plugin("chat", R"({"swearing": {"words": ["Bad"]}})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	(void)bob.Read();

	CHECK(anna.Say(L"something bad") == Lines {L"This is an automated message.", L"Please do not swear or you may be sanctioned."});
	anna.Say(L"/pm Bob Goodbye"); // this is not a word from the list
	CHECK(bob.Read() == Lines {L"Anna: Goodbye"});
	anna.Say(L"/pm Bob bad");
	CHECK(bob.Read().empty());
	CHECK(RunAsProgram(L"isonserver Anna") == Lines {L"onserver=yes\nOK\n"});

	anna.Say(L"something bad");
	Wait(20);
	CHECK(RunAsProgram(L"isonserver Anna") == Lines {L"onserver=no\nOK\n"});
}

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
	const LoadedPlugin plugin("daily_tasks", R"({"tasksPerDay": 2, "goodsToBuy": {}, "goodsToSell": {}, "npcsToKill": {}, "resetHour": 12})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/tasks reset").size() == 3);
	CHECK(anna.Say(L"/tasks reset") == Lines {L"You have already got other tasks today. You can do this again after 12:00 UTC."});
}
