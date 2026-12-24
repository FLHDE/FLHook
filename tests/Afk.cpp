#include "Test.hpp"

TEST_CASE("AFK: whoever writes to the player is told that they are away")
{
	const LoadedPlugin afk("afk");
	const LoadedPlugin chat("chat");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	(void)bob.Read();

	CHECK(anna.Say(L"/afk") == Lines {L"Anna is now away from keyboard.", L"Use the /back command to stop sending automatic replies to PMs."});
	CHECK(bob.Read() == Lines {L"Anna is now away from keyboard."});
	CHECK(anna.Say(L"/afk") == Lines {L"You are already marked as AFK."});

	CHECK(bob.Say(L"Hello") == Lines {L"Bob: Hello"}); // this is for everyone in the system
	CHECK(bob.Say(L"Hello", anna.client) == Lines {L"This user is away from keyboard.", L"Bob: Hello"});
	CHECK(bob.Say(L"/pm Anna Hello") == Lines {L"Bob: Hello", L"This user is away from keyboard."});
	CHECK(anna.Read() == Lines {L"Bob: Hello", L"Bob: Hello", L"Bob: Hello"});

	CHECK(anna.Say(L"/back") == Lines {L"Anna has returned"});
	CHECK(anna.Say(L"/back") == Lines {L"You are not marked as AFK."});
	CHECK(bob.Say(L"/pm Anna Hello") == Lines {L"Bob: Hello"});
}

TEST_CASE("AFK: players are back when they write something, but not when they type a command")
{
	const LoadedPlugin plugin("afk");
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.Say(L"/afk");
	(void)bob.Read();

	anna.Say(L"/help");
	CHECK(bob.Read().empty());
	anna.Say(L"Hello");
	CHECK(bob.Read() == Lines {L"Anna: Hello", L"Anna has returned"});
}
