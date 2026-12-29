#include "Test.hpp"
#include "Window/SettingValues.hpp"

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
	SETTING(name);
	int guns = 2;
	SETTING(guns, "How many guns the ship has.", Min(1));
	int turrets = 0;
	SETTING(turrets);
};

/** @brief Settings with each kind of value. */
struct Example final : Reflectable
{
	std::string File() override { return "tests.json"; }

	uint hour = 4;
	SETTING(hour, "From 0 to 23.", Max(23));
	float speed = 1.5f;
	SETTING(speed);
	Size size = Size::Small;
	SETTING(size);
	MessageColor color = MessageColor::Red;
	SETTING(color);
	TextStyle style = {MessageColor::Orange, MessageFormat::Big};
	SETTING(style);
	std::vector<std::wstring> tags = {L"[LN]"};
	SETTING(tags);
	std::map<std::string, Freighter> ships = {{"li_freighter", {}}};
	SETTING(ships);
};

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
	const auto settings = Read(R"({"hour": 7, "speed": 2.5, "size": "Large", "color": "#00FF7f", "tags": ["a", "b"], "ships": {"x": {"guns": 5}}})");
	CHECK(settings.hour == 7);
	CHECK(settings.speed == 2.5f);
	CHECK(settings.size == Size::Large);
	CHECK(static_cast<uint>(settings.color) == 0x00FF7F);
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

	const auto style = Read(R"({"style": {"format": "Small"}})").style;
	CHECK(style.color == MessageColor::Orange);
	CHECK(style.format == MessageFormat::Small);
	CHECK(Read(R"({"style": {"color": "orange"}})").style.color == MessageColor::Orange);
}

TEST_CASE("Choices and colors are words in the file")
{
	CHECK(Read(R"({"size": "large"})").size == Size::Large);

	(void)TakeConsole();
	const auto settings = Read(R"({"hour": 7, "size": "huge", "color": 255})");
	CHECK(settings.hour == 7);
	CHECK(settings.size == Size::Small);
	CHECK(settings.color == MessageColor::Red);
	const auto console = TakeConsole();
	REQUIRE(console.size() == 3);
	CHECK(console[0].ends_with(R"(tests.json: size can't be "huge" (it can be Small, Large), so it is "Small")"));
	CHECK(console[1].ends_with(R"(tests.json: color can't be 255 (a color looks like "#FF8000"), so it is "#FF0000")"));

	Example example;
	example.size = Size::Large;
	Serializer::SaveToJson(example);
	std::ifstream file("tests.json");
	const auto json = nlohmann::json::parse(file);
	file.close();
	std::filesystem::remove("tests.json");
	CHECK(json["size"] == "Large");
	CHECK(json["color"] == "#FF0000");
}

TEST_CASE("There is a copy of settings that are removed from the file")
{
	std::filesystem::remove("tests.json.old");
	(void)Read(R"({"hour": 7})");
	CHECK_FALSE(std::filesystem::exists("tests.json.old"));

	for (const std::string text : {R"({"hour": 7, "minute": 30})", R"({"hour": 7, "ships": {"x": {"captain": "Trent"}}})", R"({"hour": 24})"})
	{
		(void)TakeConsole();
		(void)Read(text);
		CHECK(TakeConsole().back().ends_with("The file has been copied to tests.json.old."));
		std::ifstream copy("tests.json.old");
		CHECK(std::string((std::istreambuf_iterator<char>(copy)), {}) == text);
	}
	std::filesystem::remove("tests.json.old");
}

TEST_CASE("The window changes settings in the way that they are in the file")
{
	const auto info = Serializer::Describe<Example>();
	for (const auto& setting : info.parts)
	{
		if (setting.kind == SettingInfo::Kind::Map || setting.kind == SettingInfo::Kind::Group)
			continue; // have forms of their own
		INFO("setting: ", setting.name);
		CHECK(Window::FromText(setting, Window::ToText(setting, setting.initial)).value() == setting.initial);
	}

	const auto& size = *std::ranges::find(info.parts, "size", &SettingInfo::name);
	CHECK(Window::FromText(size, L"Large").value() == "Large");
	CHECK(Window::FromText(size, L"Huge").error() == L"has to be one from the list.");
	const auto& color = *std::ranges::find(info.parts, "color", &SettingInfo::name);
	CHECK(Window::FromText(color, L"#00ff7f").value() == "#00FF7F");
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
