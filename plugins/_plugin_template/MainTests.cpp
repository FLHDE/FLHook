// The tests of the plugin. They run in the real server of the game. What they can do is in tests/Test.hpp.

#include "Test.hpp"

TEST_CASE("Template: players see the number that they have typed")
{
	const LoadedPlugin plugin("template");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/template 5") == Lines {L"You put in the following number: 5"});
	CHECK(anna.Say(L"/template 0") == Lines {L"The number has to be more than 0."});
}

TEST_CASE("Template: the number can be decided by chance")
{
	const LoadedPlugin plugin("template", R"({"overrideUserNumber": true})");
	const Player anna(L"Anna");
	CHECK(anna.Say(L"/template 5").front().starts_with(L"The gods decided your number is actually: "));
}
