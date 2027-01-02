#include "Test.hpp"

TEST_CASE("Status File: the file lists the players, whatever letters there are in the names")
{
	const LoadedPlugin plugin("status_file", R"({"file": "status.json"})");
	const Player bjoern(L"Bj\u00F6rn \"B\"");
	uint& system = Players[bjoern.client].systemId;
	const uint newYork = std::exchange(system, CreateID("li03"));
	const Player anna(L"Anna");
	system = newYork; // The game still has the player in the list of this system. It crashes later if it can't remove them from there when they leave.

	std::ifstream file("status.json");
	const auto status = nlohmann::json::parse(file, nullptr, false);
	REQUIRE(status.contains("players"));
	REQUIRE(status["players"].size() == 2);
	const auto& player = status["players"][0];
	CHECK(player["name"] == "Bj\xC3\xB6rn \"B\"");
	CHECK(player["ship"] == "Starflier");
	CHECK(player["system"] == "K\xC3\xB6ln");
	CHECK(player["rank"] == "1");
	CHECK(player["group"] == "None");
}

TEST_CASE("Status File: the folder of the file is created, whatever letters there are in its name")
{
	const std::filesystem::path folder = L"K\u00F6ln \u0416";
	std::filesystem::remove_all(folder);
	const LoadedPlugin plugin("status_file", R"({"file": "K\u00F6ln \u0416/status.json"})");
	const Player anna(L"Anna");

	std::ifstream file(folder / "status.json");
	const auto status = nlohmann::json::parse(file, nullptr, false);
	REQUIRE(status.contains("players"));
	CHECK(status["players"].size() == 1);
	file.close();
	std::filesystem::remove_all(folder);
}

TEST_CASE("Status File: after a crash, nobody is in the file anymore when the server has started")
{
	const LoadedPlugin plugin("status_file", R"({"file": "status.json"})");
	std::ofstream("status.json") << R"({"players": [{"name": "Anna"}], "serverload": 4})";
	CallPluginsAfter(HookedCall::IServerImpl__Startup, SStartupInfo {});

	std::ifstream file("status.json");
	const auto status = nlohmann::json::parse(file, nullptr, false);
	REQUIRE(status.contains("players"));
	CHECK(status["players"].empty());
	CHECK(status.contains("serverload"));
}
