#include "Test.hpp"

constexpr uint LONG_ENOUGH = 20; // to be kicked, and until the character is changed

TEST_CASE("Character Restarts: players can start again")
{
	const LoadedPlugin plugin("character_restarts", R"({"maximumCash": 5000, "restarts": {"Trader": 100, "expensive": 2000, "broken": 0}})");
	Player anna(L"Anna");
	CHECK(anna.Say(L"/restart") == Lines {L"There are no restarts on this server."}); // the files are missing
	CHECK(anna.Say(L"/restart broken") == Lines {L"This restart does not work. Please tell an admin."});

	// The files are characters
	{
		const Player bob(L"Bob");
		RunAsAdmin(L"setrep Bob fc_x_grp 0.7");
		Hk::Player::SaveChar(bob.client);
		const auto file = Hk::Client::GetCharFilePath(Players.FindAccountFromClientID(bob.client), L"Bob");
		std::filesystem::create_directories("config/restarts");
		std::filesystem::copy(file, "config/restarts/Trader.fl");
		std::filesystem::copy(file, "config/restarts/expensive.fl");
	}
	CHECK(anna.Say(L"/restart") ==
	    Lines {L"You can start over with one of these:",
	        L"Trader - 100 credits",
	        L"expensive - 2,000 credits",
	        L"Type /restart and a name. You lose everything that this character has."});
	CHECK(anna.Say(L"/restart nothing") == Lines {L"There is no restart nothing. Type /restart to see them all."});
	CHECK(anna.Say(L"/restart expensive") == Lines {L"This costs 2,000 credits, but you only have 1,000."});
	RunAsAdmin(L"setcash Anna 6000");
	CHECK(anna.Say(L"/restart trader") == Lines {L"You have too many credits. Create a new character to use a restart."});
	RunAsAdmin(L"setcash Anna 1000");

	anna.Say(L"/restart trader"); // small and large letters do not matter
	Wait(LONG_ENOUGH);
	CHECK(RunAsProgram(L"isonserver Anna") == Lines {L"onserver=no\nOK\n"});
	anna.ComeBack();
	anna.Select(L"Anna");
	CHECK(GetCash(anna) == 900);
	CHECK(Hk::Player::GetRep(anna.client, L"fc_x_grp").value() == doctest::Approx(0.7f));
}

TEST_CASE("Character Restarts: players have to be docked")
{
	const LoadedPlugin plugin("character_restarts", R"({"restarts": {"trader": 0}})");
	std::filesystem::create_directories("config/restarts");
	std::ofstream("config/restarts/trader.fl") << "[Player]";
	const Player anna(L"Anna");
	anna.Launch();
	CHECK(anna.Say(L"/restart trader") == Lines {L"You have to be docked at a base."});
}

TEST_CASE("Character Restarts: all restarts of the default settings have a character file, and the other way round")
{
	std::filesystem::remove("config/character_restarts.json");
	const LoadedPlugin plugin("character_restarts");
	const auto restarts = nlohmann::json::parse(std::ifstream("config/character_restarts.json")).at("restarts");
	std::set<std::string> names;
	for (const auto& [name, cost] : restarts.items())
	{
		names.insert(name);
		CHECK(cost > 0);
	}

	std::set<std::string> files;
	for (const auto& file : std::filesystem::directory_iterator(DOCS_FOLDER "/../plugins/character_restarts/restarts"))
	{
		files.insert(file.path().stem().string());
		CAPTURE(file.path().string());
		const auto path = file.path().string();
		CHECK(!IniGetS(path, "Player", "ship_archetype", "").empty());
		CHECK(!IniGetS(path, "Player", "base", "").empty());
	}
	CHECK(names == files);
	CHECK(names.size() == 47);
}
