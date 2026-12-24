#include "Test.hpp"

/** @brief An enum in the settings. */
enum class Size
{
	Small,
	Large,
};

/** @brief A group in the settings. */
struct Freighter final : Reflectable
{
	std::string name = "Rhino";
	int guns = 2;
	int turrets = 0;
};

/** @brief Settings with each kind of value. */
struct Example final : Reflectable
{
	std::string File() override { return "tests.json"; }
	uint hour = 4;
	float speed = 1.5f;
	Size size = Size::Small;
	std::vector<std::wstring> tags = {L"[LN]"};
	std::map<std::string, Freighter> ships = {{"li_freighter", {}}};
};

REFL_AUTO(type(Freighter), field(name), field(guns, AttrMin {1}), field(turrets))
REFL_AUTO(type(Example), field(hour, AttrMax {23u}), field(speed), field(size), field(tags), field(ships))

/**
 * @brief Reads settings as if they were in a file.
 * @param text The text of the file.
 * @return The settings.
 */
static Example Read(const std::string& text)
{
	std::ofstream("tests.json") << text;
	auto settings = Serializer::JsonToObject<Example>();
	std::filesystem::remove("tests.json");
	return settings;
}

TEST_CASE("Settings are read")
{
	const auto settings = Read(R"({"hour": 7, "speed": 2.5, "size": 1, "tags": ["a", "b"], "ships": {"x": {"guns": 5}}})");
	CHECK(settings.hour == 7);
	CHECK(settings.speed == 2.5f);
	CHECK(settings.size == Size::Large);
	CHECK(settings.tags.size() == 2);
	REQUIRE(settings.ships.contains("x"));
	CHECK(settings.ships.at("x").guns == 5);
	CHECK(settings.ships.at("x").name == "Rhino");
}

TEST_CASE("Settings that are missing have their defaults")
{
	const auto settings = Read("{}");
	CHECK(settings.hour == 4);
	CHECK(settings.ships.contains("li_freighter"));
}

TEST_CASE("Settings that can't be used are replaced by the defaults")
{
	CHECK(Read(R"({"hour": 24})").hour == 4);
	CHECK(Read(R"({"hour": "seven"})").hour == 4);
	CHECK(Read("{").hour == 4);

	const auto ship = Read(R"({"ships": {"x": {"guns": 0, "turrets": 3}}})").ships.at("x");
	CHECK(ship.guns == 2);
	CHECK(ship.turrets == 3);
}
