#include "Test.hpp"
#include "Helpers/Player/CharacterEditor.hpp"
#include "Helpers/Player/Player.hpp"

// The admin commands for characters whose players are offline, and what the window uses to change them.

/**
 * @brief Checks whether a command has worked.
 * @param command The command.
 * @return True if it has answered "OK".
 */
static bool HasWorked(const std::wstring& command)
{
	const auto lines = RunAsProgram(command);
	CAPTURE(command);
	return !lines.empty() && lines.back().find(L"OK") != std::wstring::npos;
}

/**
 * @brief Finds the lists of the game, which take some time to read.
 * @return The lists.
 */
static const GameLists& GetLists()
{
	static const auto lists = GameLists::Read();
	return *lists;
}

/**
 * @brief Reads a character that exists.
 * @param character The name of the character.
 * @return The character.
 */
static CharacterDetails Read(const std::wstring& character)
{
	const auto details = Hk::CharacterEditor::Read(character);
	REQUIRE(details.has_value());
	return details.value();
}

TEST_CASE("The file of a character stays as it is, apart from what is changed")
{
	const std::string text =
	    "; made by hand\r\n[Player]\r\nname = 0041\r\nMoney=5\r\n\r\nhouse = 0.1, a\r\nhouse = 0.2, b\r\nrank = 1\r\n[mPlayer]\r\nmoney = 7\r\n";
	CharacterFile file(text);
	CHECK(file.IsValid());
	CHECK(file.ToText() == text);
	CHECK(file.Get("money") == "5");
	CHECK(file.Get("system").empty());
	CHECK(file.GetAll("house") == std::vector<std::string> {"0.1, a", "0.2, b"});

	file.Set("money", {"6"});
	file.Set("house", {"0.3, c"});
	file.Set("rank", {});
	file.Set("base", {"li01_01_base"});
	CHECK(file.ToText() == "; made by hand\r\n[Player]\r\nname = 0041\r\nmoney = 6\r\n\r\nhouse = 0.3, c\r\nbase = li01_01_base\r\n[mPlayer]\r\nmoney = 7\r\n");
	CHECK_FALSE(CharacterFile("[mPlayer]\r\nmoney = 7\r\n").IsValid());

	CHECK(file.Get("money", "mplayer") == "7");
	CHECK(file.GetName() == L"A");
	file.SetName(L"\x0416");
	CHECK(file.Get("name") == "0416");
	CHECK(file.GetName() == L"\x0416");
}

TEST_CASE("The file of a character can be encrypted")
{
	const CharacterFile file("[Player]\r\nmoney = 6\r\n\r\n[flhook]\r\nlastTime = 5\r\nother = a = b\r\n");
	auto& isReadable = FLHookConfig::Get()->general.disableCharfileEncryption;
	const bool wasReadable = isReadable;
	for (const bool encrypt : {true, false})
	{
		CAPTURE(encrypt);
		isReadable = !encrypt;
		CHECK(file.Write("test.fl"));
		CHECK(Hk::Client::IsEncoded("test.fl") == encrypt);
		CHECK(CharacterFile::Read("test.fl").ToText() == file.ToText());
	}
	isReadable = wasReadable;

	CHECK(CharacterFile::Read("test.fl").GetSection("flhook") == std::map<std::string, std::string> {{"lastTime", "5"}, {"other", "a = b"}});
	CHECK_FALSE(CharacterFile("nothing").Write("test.fl"));
	CHECK(CharacterFile::Read("test.fl").IsValid());
	std::filesystem::remove("test.fl");
	CHECK_FALSE(CharacterFile::Read("test.fl").IsValid());
}

TEST_CASE("Admin commands change characters whose players are offline")
{
	Player anna(L"Anna");
	anna.Leave();

	CHECK(HasWorked(L"beam Anna Newark"));
	CHECK(HasWorked(L"setrep Anna fc_x_grp 0.5"));
	CHECK(HasWorked(L"addcargo Anna commodity_gold 5"));
	CHECK(HasWorked(L"addcargo Anna commodity_gold 2"));
	CHECK(HasWorked(L"addcargo Anna li_gun01_mark01 2"));
	CHECK(RunAsProgram(L"getrep Anna fc_x_grp").front() == L"feelings=0.5");
	CHECK_FALSE(HasWorked(L"beam Anna nowhere"));
	CHECK_FALSE(HasWorked(L"setrep Anna nobody 0.5"));
	CHECK_FALSE(HasWorked(L"addcargo Anna nothing 1"));
	CHECK_FALSE(HasWorked(L"addcargo Anna commodity_gold 100000"));

	anna.ComeBack();
	anna.Select(L"Anna");
	uint base = 0;
	pub::Player::GetBase(anna.client, base);
	CHECK(ToNarrow(Hk::Client::GetBaseNickByID(base).value()) == "li01_02_base");
	CHECK(Hk::Player::GetRep(anna.client, L"fc_x_grp").value() == doctest::Approx(0.5));
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_gold")) == 7);
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("li_gun01_mark01")) == 2);

	anna.Leave();
	CHECK(HasWorked(L"removecargo Anna 1 3"));
	CHECK(HasWorked(L"resetrep Anna"));
	anna.ComeBack();
	anna.Select(L"Anna");
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_gold")) + Hk::Player::CountCargo(anna.client, CreateID("li_gun01_mark01")) < 9);
	CHECK(Hk::Player::GetRep(anna.client, L"fc_x_grp").value() == doctest::Approx(-0.3));
}

TEST_CASE("The helpers for players do the same for a character who is offline")
{
	Player anna(L"Anna");
	anna.Leave();
	const std::wstring name = L"Anna";
	const auto gold = CreateID("commodity_gold");
	const auto countGold = [&] {
		int remainingHoldSize = 0;
		const auto cargo = Hk::Player::EnumCargo(name, remainingHoldSize);
		REQUIRE(cargo.has_value());
		int count = 0;
		for (const auto& item : cargo.value())
			count += item.archId == gold ? item.count : 0;
		return std::pair {count, remainingHoldSize};
	};

	const auto [noGold, room] = countGold();
	CHECK(noGold == 0);
	CHECK(Hk::Player::AddCargo(name, L"commodity_gold", 5, false).has_value());
	CHECK(Hk::Player::AddCargo(name, gold, 1, false).has_value());
	CHECK(countGold().first == 6);
	CHECK(countGold().second < room);

	int remainingHoldSize = 0;
	const auto cargo = Hk::Player::EnumCargo(name, remainingHoldSize).value();
	const auto id = static_cast<ushort>(std::ranges::find(cargo, gold, &CargoInfo::archId)->id);
	CHECK(Hk::Player::RemoveCargo(name, id, -1).has_value());
	CHECK(Hk::Player::RemoveCargo(name, 1000, 1).has_value()); // there is no such item, so nothing happens
	CHECK(countGold().first == 6);
	CHECK(Hk::Player::RemoveCargo(name, id, 2).has_value());
	CHECK(countGold().first == 4);
	CHECK(Hk::Player::RemoveCargo(name, id, 100).has_value());
	CHECK(countGold() == std::pair {0, room});

	CHECK(Hk::Player::SetRep(name, L"fc_x_grp", 0.25f).has_value());
	CHECK(Hk::Player::GetRep(name, L"fc_x_grp").value() == doctest::Approx(0.25));
	CHECK(Hk::Player::ResetRep(name).has_value());
	CHECK(Hk::Player::GetRep(name, L"fc_x_grp").value() == doctest::Approx(-0.3));
	CHECK(Hk::Player::Beam(name, L"li01_02_base").has_value());
	CHECK(Hk::Player::ReadCharacter(name).value().Get("base") == "li01_02_base");

	const std::wstring nobody = L"Nobody";
	CHECK(Hk::Player::EnumCargo(nobody, remainingHoldSize).has_error());
	CHECK(Hk::Player::AddCargo(nobody, gold, 1, false).has_error());
	CHECK(Hk::Player::RemoveCargo(nobody, 1, 1).has_error());
	CHECK(Hk::Player::GetRep(nobody, L"fc_x_grp").has_error());
	CHECK(Hk::Player::SetRep(nobody, L"fc_x_grp", 0).has_error());
	CHECK(Hk::Player::Beam(nobody, L"li01_02_base").has_error());
}

TEST_CASE("A character can be moved into space, and get another ship with other equipment")
{
	Player anna(L"Anna");
	anna.Leave();
	const auto before = Read(L"Anna");
	CHECK(before.position.y > 500); // above the planet
	auto after = before;
	after.base.clear();
	after.position = {1000, 200, -3000};
	after.credits = 1234;
	after.ship = CreateID("li_elite");
	after.equipment = Hk::ShipEquipment::GetStandard(CreateID("ge_fighter"));
	after.equipment.push_back({CreateID("li_gun01_mark02"), "HpWeapon01"});
	after.cargo = {{.archetype = CreateID("commodity_gold"), .count = 3}};
	REQUIRE(Hk::CharacterEditor::Save(before, after).has_value());

	anna.ComeBack();
	anna.Select(L"Anna");
	anna.Launch();
	const uint ship = GetShip(anna);
	REQUIRE(ship);
	Vector position {};
	Matrix orientation {};
	pub::SpaceObj::GetLocation(ship, position, orientation);
	CHECK(position.x == doctest::Approx(1000));
	CHECK(position.z == doctest::Approx(-3000));
	CHECK(Players[anna.client].shipArchetype == CreateID("li_elite"));
	CHECK(GetCash(anna) == 1234);
	CHECK(Hk::Player::HasMounted(anna.client, CreateID("li_gun01_mark02")));
	CHECK(Hk::Player::CountCargo(anna.client, CreateID("commodity_gold")) == 3);
}

TEST_CASE("Nothing is saved if a character is wrong, or if the player has bought something meanwhile")
{
	const Player anna(L"Anna");
	const auto before = Read(L"Anna");
	auto after = before;
	after.ship = CreateID("no_ship");
	CHECK(Hk::CharacterEditor::Save(before, after).error() == Error::InvalidShip);

	after = before;
	after.cargo.push_back({.archetype = CreateID("no_cargo")});
	CHECK(Hk::CharacterEditor::Save(before, after).error() == Error::InvalidGood);

	after.cargo = {{.archetype = CreateID("commodity_gold"), .count = 100'000}};
	CHECK(Hk::CharacterEditor::Save(before, after).error() == Error::NotEnoughRoom);
	CHECK(IsOnline(anna));

	RunAsAdmin(L"addcargo Anna commodity_gold 1");
	after.cargo = {{.archetype = CreateID("commodity_gold"), .count = 2}};
	CHECK(Hk::CharacterEditor::Save(before, after).error() == Error::ChangedMeanwhile);
	CHECK_FALSE(IsOnline(anna));
	CHECK(Read(L"Anna").cargo.size() == 1);

	// This does not depend on the ship
	after = before;
	after.credits = 777;
	CHECK(Hk::CharacterEditor::Save(before, after).has_value());
	CHECK(Read(L"Anna").credits == 777);
	CHECK(Read(L"Anna").cargo.size() == 1);
}

TEST_CASE("The last change to a character can be undone")
{
	const Player anna(L"Anna");
	std::filesystem::remove_all(CoreGlobals::GetConst()->accountsPath + "..\\..\\Character copies"); // of other tests
	RunAsAdmin(L"setcash Anna 500");
	CHECK_FALSE(HasWorked(L"restorechar Anna"));
	anna.Leave();
	CHECK(HasWorked(L"beam Anna Newark"));
	const auto changed = Read(L"Anna");

	CHECK(HasWorked(L"restorechar Anna"));
	CHECK(Read(L"Anna").base != changed.base);
	CHECK(Read(L"Anna").credits == 500);
	CHECK(HasWorked(L"restorechar Anna"));
	CHECK(Read(L"Anna").base == changed.base);
}

TEST_CASE("The file of a character can be replaced, whether the player is online or not")
{
	Player anna(L"Anna");
	for (const uint cash : {111, 222})
	{
		CAPTURE(cash);
		RunAsAdmin(L"savechar Anna");
		std::wstring text;
		const auto lines = Hk::Player::ReadCharFile(L"Anna");
		REQUIRE(lines.has_value());
		for (const auto& line : lines.value())
			text += (line.starts_with(L"money") ? std::format(L"money = {}", cash) : line) + L"\\n";
		CHECK(HasWorked(L"writecharfile Anna " + text));
		CHECK_FALSE(IsOnline(anna)); // who was online the first time
		CHECK(Read(L"Anna").credits == cash);
	}
	CHECK_FALSE(HasWorked(L"writecharfile Anna nonsense"));

	anna.ComeBack();
	anna.Select(L"Anna");
	CHECK(GetCash(anna) == 222);
}

TEST_CASE("Characters can be moved to another account")
{
	const Player anna(L"Anna");
	Player bob(L"Bob");
	RunAsAdmin(L"setcash Anna 4321");
	anna.CreateCharacter(L"Anna2");
	anna.CreateCharacter(L"Anna3");

	const auto isWithBob = [&bob](const std::wstring& character) {
		return Hk::Client::GetAccountID(Hk::Client::GetAccountByCharName(character).value()).value() == bob.account;
	};
	CHECK(HasWorked(L"movechar Anna2 Bob"));
	CHECK(isWithBob(L"Anna2"));
	CHECK_FALSE(isWithBob(L"Anna"));
	CHECK_FALSE(IsOnline(bob));
	CHECK_FALSE(HasWorked(L"movechar Anna2 Bob"));

	CHECK(HasWorked(L"movechar Anna Bob all"));
	CHECK(isWithBob(L"Anna"));
	CHECK(isWithBob(L"Anna3"));

	bob.ComeBack();
	bob.Select(L"Anna");
	CHECK(GetCash(bob) == 4321);
}

TEST_CASE("No character is moved to an account that has no room for all of them")
{
	const Player anna(L"Anna");
	const Player bob(L"Bob");
	anna.CreateCharacter(L"Anna2");
	for (const auto* name : {L"Bob2", L"Bob3", L"Bob4"})
		bob.CreateCharacter(name);

	CHECK_FALSE(HasWorked(L"movechar Anna Bob all"));
	CHECK(HasWorked(L"movechar Anna Bob"));
	CHECK_FALSE(HasWorked(L"movechar Anna2 Bob"));
	CHECK(Read(L"Anna2").name == L"Anna2");
}

TEST_CASE("The game knows everything in the list of equipment")
{
	// For each other ID, FLServer opens a log file and writes a line, for which the server can stand still for several seconds
	const auto& equipment = GetLists().Get(GameList::Equipment);
	CHECK_FALSE(equipment.empty());
	for (const auto& item : equipment)
	{
		CAPTURE(item.nickname);
		CHECK(Archetype::GetEquipment(item.id));
	}
}

TEST_CASE("An admin can only choose equipment that fits, and the rest of the ship is not lost")
{
	const auto ship = CreateID("ge_fighter");
	auto equipment = Hk::ShipEquipment::GetStandard(ship);
	CHECK(equipment.size() == 2);
	equipment.push_back({CreateID("li_gun01_mark01"), "HpWeapon01"});
	equipment.push_back({CreateID("SmallWhite"), "HpRunningLight01"});
	equipment.push_back({CreateID("no_longer_there"), "HpWeapon09"});

	const auto layout = Hk::ShipEquipment::GetLayout(ship, equipment, GetLists());
	CHECK(layout.holdSize == 50);
	const auto check = [&layout](const std::string& hardpoint, const std::string& kind, const char* item, const std::vector<const char*>& choices) {
		CAPTURE(hardpoint);
		CAPTURE(kind);
		const auto slot = std::ranges::find_if(layout.slots, [&](const ShipSlot& other) { return other.hardpoint == hardpoint && other.kind == kind; });
		REQUIRE(slot != layout.slots.end());
		CHECK(slot->item.archetype == (item ? CreateID(item) : 0));
		for (const char* choice : choices)
			CHECK(std::ranges::find(slot->choices, CreateID(choice)) != slot->choices.end());
		if (choices.empty())
			CHECK(slot->choices.empty());
	};
	check("HpWeapon01", "Gun", "li_gun01_mark01", {"li_gun01_mark01", "li_gun01_mark02"});
	check("HpShield01", "Shield", nullptr, {}); // The only shield is for freighters
	check("", "Engine", "engine", {"engine", "engine_red"});
	check("", "Power plant", "power", {"power"});
	check("HpRunningLight01", "Light", "SmallWhite", {"SmallWhite", "SmallRed"});
	check("HpWeapon09", "Other", "no_longer_there", {});

	const auto gun = std::ranges::find(layout.slots, "HpWeapon01", &ShipSlot::hardpoint);
	CHECK(std::ranges::find(gun->choices, CreateID("engine")) == gun->choices.end());
	CHECK(std::ranges::find(gun->choices, CreateID("li_freighter_shield")) == gun->choices.end());
	const auto freighter = Hk::ShipEquipment::GetLayout(CreateID("li_freighter"), {}, GetLists());
	CHECK(std::ranges::find(freighter.slots, "HpShield01", &ShipSlot::hardpoint)->choices == std::vector<uint> {CreateID("li_freighter_shield")});
	CHECK(Hk::ShipEquipment::GetLayout(CreateID("no_ship"), {}, GetLists()).slots.empty());
}

TEST_CASE("A character keeps the mail with a new name")
{
	const Player anna(L"Anna");
	REQUIRE(MailManager::Get()->SendNewMail(L"Anna", {.subject = "Hello", .author = "Bob", .body = "How are you?"}).has_value());
	CHECK(HasWorked(L"rename Anna Cleo"));
	CHECK(MailManager::Get()->GetUnreadMail(L"Cleo").value() == 1);
}
