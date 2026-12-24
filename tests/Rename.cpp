#include "Test.hpp"

constexpr uint LONG_ENOUGH = 20; // to be kicked, and until the character is changed

TEST_CASE("Rename: players can rename their character")
{
	const LoadedPlugin plugin("rename", R"({"allowRename": true, "renameCost": 1000})");
	Player anna(L"Anna");
	RunAsAdmin(L"setcash Anna 5000");

	anna.Say(L"/rename Cleo");
	Wait(LONG_ENOUGH);
	CHECK(RunAsAdmin(L"getcash Anna").front().starts_with(L"ERR"));
	CHECK(RunAsAdmin(L"getcash Cleo") == Lines {L"cash=4000\nOK\n"});

	anna.ComeBack();
	anna.Select(L"Cleo");
	CHECK(anna.Say(L"Hello") == Lines {L"Cleo: Hello"});
	CHECK(RunAsAdmin(L"getcash Cleo") == Lines {L"cash=4000\nOK\n"});
}

TEST_CASE("Rename: only those who know the password can use a tag")
{
	const LoadedPlugin plugin("rename", R"({"allowRename": true, "protectTags": true, "tagCost": 1000})");
	const Player anna(L"Anna");
	const Player bobby(L"Bobby");
	RunAsAdmin(L"setcash Anna 5000");
	anna.Say(L"/maketag [LN] secret The Navy");
	anna.Say(L"/tagpass [LN] secret member");
	CHECK(Hk::Player::GetCash(anna.client).value() == 4000);

	bobby.Say(L"/rename [LN]Bobby");
	bobby.Say(L"/rename [LN]Bobby wrong");
	Wait(LONG_ENOUGH);
	CHECK(RunAsAdmin(L"isonserver Bobby") == Lines {L"onserver=yesOK\n"});

	bobby.Say(L"/rename [LN]Bobby member");
	Wait(LONG_ENOUGH);
	CHECK(RunAsAdmin(L"getcash [LN]Bobby") == Lines {L"cash=1000\nOK\n"});
}

TEST_CASE("Rename: players can move a character to another account")
{
	const LoadedPlugin plugin("rename", R"({"allowMoving": true, "moveCost": 1000})");
	const Player anna(L"Anna");
	Player bob(L"Bob");
	RunAsAdmin(L"setcash Anna 7000");
	RunAsAdmin(L"setcash Bob 5000");

	bob.Say(L"/movechar Anna code"); // she has not allowed it yet
	anna.Say(L"/movecode code");
	bob.Say(L"/movechar Anna wrong");
	Wait(LONG_ENOUGH);
	CHECK(RunAsAdmin(L"isonserver Anna") == Lines {L"onserver=yesOK\n"});

	bob.Say(L"/movechar Anna code");
	Wait(LONG_ENOUGH);
	CHECK(RunAsAdmin(L"getcash Bob") == Lines {L"cash=4000\nOK\n"});

	bob.ComeBack();
	bob.Select(L"Anna");
	CHECK(bob.Say(L"Hello") == Lines {L"Anna: Hello"});
	CHECK(RunAsAdmin(L"getcash Anna") == Lines {L"cash=7000\nOK\n"});
}
