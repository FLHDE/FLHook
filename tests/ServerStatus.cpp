#include "Test.hpp"

TEST_CASE("Server Status: the file lists the players, whatever letters there are in the names")
{
	const LoadedPlugin plugin("server_status", R"({"file": "status.json"})");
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
