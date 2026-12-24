#include "Test.hpp"

constexpr uint LONG_ENOUGH = 20; // to be kicked, and until the character is changed

TEST_CASE("Wardrobe: players can change how they look")
{
	const LoadedPlugin plugin("wardrobe", R"({"heads": {"Trent": "li_trent_head", "edo": "pi_pirate2_head"}, "bodies": {}})");
	Player anna(L"Anna");
	CHECK(anna.Say(L"/wardrobe head") == Lines {L"Trent, edo", L"Type /wardrobe head and a name to change it."});
	CHECK(anna.Say(L"/wardrobe body") == Lines {L"There is nothing that you could choose."});
	CHECK(anna.Say(L"/wardrobe head nobody") == Lines {L"There is no head nobody. Type /wardrobe head to see what you can choose."});

	const auto file = Hk::Client::GetCharFilePath(Players.FindAccountFromClientID(anna.client), L"Anna");
	anna.Say(L"/wardrobe head EDO"); // small and large letters do not matter
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"isonserver Anna") == Lines {L"onserver=no\nOK\n"});
	FlcDecodeFile(file.c_str(), file.c_str());
	CHECK(IniGetS(file, "Player", "head", "") == "pi_pirate2_head");
}

TEST_CASE("Wardrobe: players have to be docked")
{
	const LoadedPlugin plugin("wardrobe");
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(anna.Say(L"/wardrobe head") == Lines {L"You have to be docked at a base."});
}
