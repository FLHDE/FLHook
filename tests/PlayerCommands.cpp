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
	CHECK(anna.Say(L"/help time") == Lines {L"/time", L"Prints the current server time."});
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
}

TEST_CASE("Chat: players can save messages")
{
	const LoadedPlugin plugin("chat");
	const Player anna(L"Anna");

	CHECK(anna.Say(L"/setmsg 5 Hello there").front() == L"Saved. Type /5 to send it.");
	CHECK(anna.Say(L"/showmsgs") == Lines {L"/5 Hello there"});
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
	CHECK(cleo.Read().empty());
}
