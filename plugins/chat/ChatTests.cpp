#include "Test.hpp"

TEST_CASE("Chat: players can save messages")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");

	CHECK(anna.Say(L"/setmsg 5 Hello there").front() == L"Saved. Type /5 to send it.");
	CHECK(anna.Say(L"/setmsg") == Lines {L"/5 Hello there"});
	CHECK(anna.Say(L"/5") == Lines {L"Anna: Hello there"});

	anna.Say(L"/setmsg 6 Attack #t");
	CHECK(anna.Say(L"/6") == Lines {L"You have not targeted a player."});
}

TEST_CASE("Chat: saved messages go to those who also read the normal chat")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	RunAsAdmin(L"beam Bob li03_01_base"); // to another system
	anna.Say(L"/setmsg 5 Hello");
	auto& defaultChat = FLHookConfig::Get()->messages.defaultChat;
	defaultChat = FLHookConfig::ChatRange::System;
	(void)bob.Read();

	CHECK(anna.Say(L"/5") == Lines {L"Anna: Hello"});
	CHECK(bob.Read().empty());
	CHECK(anna.Say(L"/u5") == Lines {L"Anna: Hello"});
	CHECK(bob.Read() == Lines {L"Anna: Hello"});

	defaultChat = FLHookConfig::ChatRange::Universe;
	CHECK(anna.Say(L"/5") == Lines {L"Anna: Hello"});
	CHECK(bob.Read() == Lines {L"Anna: Hello"});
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

TEST_CASE("Chat: answers don't reach a player who has chosen another character since then")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.CreateCharacter(L"Berta");
	bob.Say(L"/pm Anna Hello");

	bob.GoToCharacterList();
	CHECK(anna.Say(L"/r Hi") == Lines {L"Nobody who is online has sent you a private message."});
	bob.Select(L"Berta");
	CHECK(anna.Say(L"/r Hi") == Lines {L"Nobody who is online has sent you a private message."});
}

TEST_CASE("Chat: answers still reach a player who has died")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	bob.Launch();
	anna.Launch();
	anna.Target(GetShip(bob));
	bob.Say(L"/pm Anna Hello");

	DestroyShip(bob, DamageCause::Collision);
	bob.GoToCharacterList(); // the game does this before it selects the same character again
	Wait(1);
	CHECK(anna.Say(L"/r") == Lines {L"Nobody who is online has sent you a private message."});
	CHECK(anna.Say(L"/target Hi") == Lines {L"You have not targeted a player."});
	bob.Select(L"Bob");
	(void)bob.Read();

	CHECK(anna.Say(L"/r") == Lines {L"The last private message is from Bob."});
	anna.Say(L"/r Hi");
	CHECK(bob.Read() == Lines {L"Anna: Hi"});
	anna.Say(L"/target Are you there?");
	CHECK(bob.Read() == Lines {L"Anna: Are you there?"});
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

TEST_CASE("Chat: the short form of a saved message is switched off together with /setmsg")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");
	CHECK_FALSE(anna.Say(L"/5").front().starts_with(L"There is no command /5"));

	auto& disabled = FLHookConfig::Get()->general.disabledCommands;
	disabled = {L"/setmsg"};
	CHECK(anna.Say(L"/5").front().starts_with(L"There is no command /5"));
	disabled.clear();
}

TEST_CASE("Chat: players see the greeting when they log in with a character, and not after a death")
{
	const LoadedPlugin plugin("chat", R"({"greeting": [{"text": "Hello there"}]})");
	const Player anna(L"Anna");
	anna.CreateCharacter(L"Berta");
	const auto isGreeted = [&anna](const std::wstring& character) {
		(void)anna.Read();
		anna.GoToCharacterList(); // the game also does this after a death
		anna.Select(character);
		return std::ranges::count(anna.Read(), L"Hello there") == 1;
	};
	CHECK(isGreeted(L"Anna"));
	CHECK(isGreeted(L"Berta"));
	CHECK(isGreeted(L"Anna"));

	anna.Launch();
	DestroyShip(anna, DamageCause::Collision);
	CHECK_FALSE(isGreeted(L"Anna"));
	CHECK(isGreeted(L"Anna")); // only once for each death

	anna.Launch();
	DestroyShip(anna, DamageCause::Collision);
	CHECK(isGreeted(L"Berta"));
}

TEST_CASE("Chat: the greeting comes before everything else that players are told when they log in")
{
	const LoadedPlugin tasks("daily_tasks", R"({"goodsToBuy": {}, "goodsToSell": {}, "npcsToKill": {}, "playersToKill": {"minimum": 1, "maximum": 1}})");
	const LoadedPlugin plugin("chat", R"({"greeting": [{"text": "Hello there"}, {"text": "Have fun"}]})");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	const auto logIn = [&](const std::wstring& character) {
		anna.GoToCharacterList();
		anna.CreateCharacter(character);
		bob.Say(L"/pm " + character + L" Hello");
		(void)anna.Read();
		anna.Select(character);
		return anna.Read();
	};
	Lines expected = {L"Hello there",
	    L"Have fun",
	    L"You have new daily tasks. Type /tasks to see them.",
	    L"You have 1 unread mail. Type /mail to see it.",
	    L"To get a list of available commands, type \"/help\" in chat."};
	CHECK(logIn(L"Berta") == expected);

	auto& showsHelp = FLHookConfig::Get()->messages.helpMessage;
	showsHelp = false;
	expected.pop_back();
	CHECK(logIn(L"Carla") == expected);
	showsHelp = true;
}
