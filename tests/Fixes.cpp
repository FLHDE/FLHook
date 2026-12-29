#include "Test.hpp"
#include "Hooks/Engine/Engine.hpp"
#include <thread>

/** @brief Switches a fix off until the end of the block, to see the mistake of the game. */
class SwitchedOff
{
	bool& setting_;

  public:
	explicit SwitchedOff(bool& setting) : setting_(setting) { setting_ = false; }
	~SwitchedOff() { setting_ = true; }
	SwitchedOff(const SwitchedOff&) = delete;
	SwitchedOff& operator=(const SwitchedOff&) = delete;
};

constexpr ushort UPDATE_OBJECT = 0x101;
constexpr ushort ACTIVATE_EQUIP = 0x108;
constexpr ushort ACTIVATE_CRUISE = 0x10E;
constexpr ushort CREATE_SHIP = 0x204;
constexpr ushort DAMAGE_OBJECT = 0x205;

const Vector FAR_AWAY = {60000, 0, 0};
const Vector NEAR_THE_CENTER = {300, 0, 0}; // where ships of the tests appear
const Matrix NO_ROTATION = EulerMatrix({0, 0, 0});

/**
 * @brief Finds what the server has told a player about a ship since the last time.
 * @param player The player.
 * @param ship The ship.
 * @return The types of the packets.
 */
static std::set<ushort> TakePacketsAbout(const Player& player, uint ship)
{
	std::set<ushort> types;
	const std::string_view id(reinterpret_cast<const char*>(&ship), sizeof(ship));
	for (const auto& packet : FakeNetwork::TakePackets(player.client))
	{
		if (std::string_view(reinterpret_cast<const char*>(packet.data()), packet.size()).find(id) != std::string_view::npos)
			types.insert(*reinterpret_cast<const ushort*>(packet.data()));
	}
	return types;
}

/**
 * @brief Lets a player fly to the center of the system, and finds what the server tells them about a ship there.
 * @param player The player.
 * @param ship The ship.
 * @return The types of the packets.
 */
static std::set<ushort> ComeNear(const Player& player, uint ship)
{
	for (const auto& place : {FAR_AWAY, NEAR_THE_CENTER})
	{
		FakeNetwork::TakePackets(player.client);
		for (int i = 0; i < 2; i++) // after one message, the server thinks that the ship flies on at the speed it came with
		{
			player.SendPosition(place, NO_ROTATION);
			Wait(1);
		}
	}
	return TakePacketsAbout(player, ship);
}

/**
 * @brief Finds a piece of equipment of a ship.
 * @param ship The ship.
 * @param type What it is.
 * @return The piece of equipment.
 */
static CEquip& Find(uint ship, CEquip::Class type)
{
	auto* object = FindShip(ship);
	REQUIRE(object);
	auto* equipment = GetEquipment(*object).FindFirst(type);
	REQUIRE(equipment);
	return *equipment;
}

TEST_CASE("Players see how much of a shield is left when a ship comes into view")
{
	const Player anna(L"Anna");
	anna.Launch();
	const uint ship = CreateNpc("fc_x_grp", "li_freighter", "li_freighter_loadout");
	auto& shield = Find(ship, CEquip::Shield);
	shield.SetHitPoints(shield.GetMaxHitPoints() / 2);
	{
		const SwitchedOff off(FLHookConfig::Get()->fixes.syncShields);
		const auto packets = ComeNear(anna, ship);
		CHECK(packets.contains(CREATE_SHIP));
		CHECK(!packets.contains(DAMAGE_OBJECT));
	}

	CHECK(ComeNear(anna, ship).contains(DAMAGE_OBJECT));
	shield.SetHitPoints(shield.GetMaxHitPoints());
	CHECK(!ComeNear(anna, ship).contains(DAMAGE_OBJECT));

	CHECK(!ComeNear(anna, ship).contains(ACTIVATE_EQUIP));
	shield.Activate(false);
	CHECK(ComeNear(anna, ship).contains(ACTIVATE_EQUIP));
	pub::SpaceObj::Destroy(ship, DestroyType::VANISH);
}

TEST_CASE("The server knows what the engine of a player does")
{
	const Player anna(L"Anna");
	anna.Launch();
	const uint ship = GetShip(anna);
	const auto& engine = Find(ship, CEquip::Engine);
	const auto fly = [&](float throttle) {
		SSPObjUpdateInfo update {};
		update.ship = ship;
		update.vPos = NEAR_THE_CENTER;
		update.vDir = Hk::Math::MatrixToQuaternion(NO_ROTATION);
		update.dTimestamp = Timing::GetGlobalTime();
		update.fThrottle = throttle;
		GetServer().SPObjUpdate(update, anna.client);
		return FindShip(ship)->get_throttle();
	};

	CHECK(fly(0.7f) == 0.7f);
	GetServer().ActivateEquip(anna.client, {ship, engine.GetID(), false});
	CHECK(FindShip(ship)->get_throttle() == 0);
	CHECK(fly(0) == 0);
	CHECK(!engine.IsActive());
	GetServer().ActivateCruise(anna.client, {ship, true});
	CHECK(engine.IsActive());
}

TEST_CASE("Players see that a ship is in cruise when it comes into view")
{
	const Player anna(L"Anna");
	anna.Launch();
	const uint ship = GetShip(anna);
	GetServer().ActivateCruise(anna.client, {ship, true});
	REQUIRE(FindShip(ship)->is_cruise_active());

	const auto enter = [ship](const Player& player) {
		FakeNetwork::TakePackets(player.client);
		player.Launch();
		Wait(1);
		return TakePacketsAbout(player, ship);
	};
	{
		const SwitchedOff off(FLHookConfig::Get()->fixes.syncEngines);
		const auto packets = enter(Player(L"Bob"));
		CHECK(packets.contains(CREATE_SHIP));
		CHECK(!packets.contains(ACTIVATE_CRUISE));
	}
	CHECK(enter(Player(L"Berta")).contains(ACTIVATE_CRUISE));
}

TEST_CASE("Jump gates end cruise")
{
	const Player anna(L"Anna");
	anna.Launch();
	const uint ship = GetShip(anna);
	const uint station = CreateID("li01_01");
	const uint gate = CreateID("li01_to_li03");
	const auto findPackets = [&] {
		std::set<ushort> types;
		for (const auto& packet : FakeNetwork::TakePackets(anna.client))
			types.insert(*reinterpret_cast<const ushort*>(packet.data()));
		return types;
	};

	GetServer().ActivateCruise(anna.client, {ship, true});
	findPackets();
	IEngineHook::DockCall(ship, station, 0, PROCEED_DOCK);
	IEngineHook::DockCall(ship, gate, 0, DOCK_IN_USE);
	CHECK(!findPackets().contains(ACTIVATE_CRUISE));
	CHECK(FindShip(ship)->is_cruise_active());
	IEngineHook::DockCall(ship, gate, 0, PROCEED_DOCK);
	CHECK(findPackets().contains(ACTIVATE_CRUISE));
	CHECK(!FindShip(ship)->is_cruise_active());

	FindShip(ship)->set_throttle(1);
	GetServer().JumpInComplete(Players[anna.client].systemId, ship);
	CHECK(FindShip(ship)->get_throttle() == 0);
	CHECK(findPackets().contains(UPDATE_OBJECT));
}

TEST_CASE("Missions end when a player selects another character or leaves")
{
	constexpr uint MISSION = 12345;
	const Player anna(L"Anna");
	anna.CreateCharacter(L"Berta");
	const auto getMission = [&] {
		uint mission = 0;
		pub::Player::GetMsnID(anna.client, mission);
		return mission;
	};

	anna.GoToCharacterList();
	anna.Select(L"Anna");
	pub::Player::SetMsnID(anna.client, MISSION, 0, false, 0);
	REQUIRE(getMission() == MISSION);
	anna.GoToCharacterList();
	anna.Select(L"Anna");
	CHECK(getMission() == MISSION);
	anna.GoToCharacterList();
	anna.Select(L"Berta");
	CHECK(getMission() == 0);

	pub::Player::SetMsnID(anna.client, MISSION, 0, false, 0);
	anna.Leave();
	CHECK(getMission() == 0);
}

TEST_CASE("A new ship only keeps the nanobots and shield batteries that fit in, and the player gets the price of the others")
{
	const Player anna(L"Anna");
	const auto buy = [&](const char* package) {
		EquipDescList equipment;
		for (const auto& [item, count] : std::vector<std::pair<const char*, int>> {{"power", 1}, {"engine", 1}, {"ge_s_repair_01", 8}, {"ge_s_battery_01", 5}})
		{
			EquipDesc description;
			description.iArchId = CreateID(item);
			description.iCount = count;
			equipment.equip.push_back(description);
		}
		anna.Buy(package, 1);
		const uint cash = GetCash(anna);
		GetServer().ReqEquipment(equipment, anna.client);
		const auto& items = Players[anna.client].equipDescList.equip;
		std::map<uint, int> counts;
		for (const auto& item : items)
			counts[item.iArchId] = item.iCount;
		return std::tuple {counts[CreateID("ge_s_repair_01")], counts[CreateID("ge_s_battery_01")], items.size(), GetCash(anna) - cash};
	};

	CHECK(buy("li_freighter_package") == std::tuple {0, 3, 3u, 8 * 50 + 2 * 40u});
	CHECK(buy("ge_fighter_package") == std::tuple {8, 5, 4u, 0u}); // there is room for 10 of each
	CHECK(buy("commodity_gold") == std::tuple {8, 5, 4u, 0u});     // no ship
}

/** @brief Opens a file, so that nobody else can write to it, delete or replace it. A virus scanner does that with files that have just been written. */
class UsedByAnotherProgram
{
	HANDLE file_;

  public:
	explicit UsedByAnotherProgram(const std::string& path)
	    : file_(CreateFileA(path.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr))
	{
		REQUIRE(file_ != INVALID_HANDLE_VALUE);
	}
	~UsedByAnotherProgram() { CloseHandle(file_); }
	UsedByAnotherProgram(const UsedByAnotherProgram&) = delete;
	UsedByAnotherProgram& operator=(const UsedByAnotherProgram&) = delete;
};

TEST_CASE("Characters are saved, even if another program uses their files for a moment")
{
	const Player anna(L"Anna");
	anna.Launch();
	(void)RunAsAdmin(L"savechar Anna");
	const std::string characterFile = Hk::Client::GetCharFilePath(Players[anna.client].Account, L"Anna");
	const std::string newFile = std::filesystem::path(characterFile).parent_path().parent_path().string() + "\\temp.fl";
	const auto isSaved = [](std::wstring_view line) {
		const auto lines = RunAsAdmin(L"readcharfile Anna");
		return std::ranges::any_of(lines, [line](const auto& text) { return text.find(line) != std::wstring::npos; });
	};

	int cash = 1000;
	for (const auto& file : {characterFile, newFile})
	{
		CAPTURE(file);
		cash++;
		(void)RunAsAdmin(std::format(L"setcash Anna {}", cash));
		auto usedFile = std::make_unique<UsedByAnotherProgram>(file);
		std::thread otherProgram([&usedFile] {
			Sleep(50);
			usedFile.reset();
		});
		(void)RunAsAdmin(L"savechar Anna");
		otherProgram.join();
		CHECK(isSaved(std::format(L"money = {}", cash)));
	}

	// If it takes too long, at least the old file stays
	(void)RunAsAdmin(L"setcash Anna 5000");
	{
		const UsedByAnotherProgram usedFile(characterFile);
		(void)RunAsAdmin(L"savechar Anna");
		CHECK(isSaved(std::format(L"money = {}", cash)));
	}
	(void)RunAsAdmin(L"savechar Anna");
	CHECK(isSaved(L"money = 5000"));
}
