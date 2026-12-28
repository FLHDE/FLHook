#include "Test.hpp"
#include "Hooks/Install.hpp"

TEST_CASE("The server goes on after a crash")
{
	// Where the game finds two of the functions that crash sometimes. They get something that is not an object.
	const auto findRoot = *reinterpret_cast<CObject*(__cdecl**)(void*)>(SRV_ADDR(0x84018));
	auto* noObject = reinterpret_cast<void*>(0x10);
	CHECK(findRoot(noObject) == noObject);

	const auto functionOfObject = *reinterpret_cast<char(__fastcall**)(void*, void*, int)>(CONTENT_ADDR(0x11C970));
	CHECK(functionOfObject(noObject, nullptr, 0) == 0);
}

/** @brief Crashes in the middle of a calculation, while all eight registers of the processor for floating-point numbers are in use. */
static void CrashInCalculation()
{
	__asm {
		fld1
		fld1
		fld1
		fld1
		fld1
		fld1
		fld1
		fld1
		xor eax, eax
		mov eax, [eax]
	}
}

TEST_CASE("The game calculates correctly after a crash")
{
	_set_se_translator(SEHException::Translator);
	bool hasCrashed = false;
	try
	{
		CrashInCalculation();
	}
	catch (const SEHException&)
	{
		hasCrashed = true;
	}
	CHECK(hasCrashed);

	float sum = 0;
	__asm {
		fld1
		fld1
		faddp st(1), st
		fstp sum
	}
	CHECK(sum == 2);
}

TEST_CASE("Plugins get no damage if a ship is destroyed without any")
{
	const LoadedPlugin plugin("community_goals");
	auto* object = GetInspect(CreateNpc("fc_x_grp"));
	const char* table = *reinterpret_cast<const char* const*>(object);
	const auto function = *reinterpret_cast<const DWORD*>(table + (SRV_ADDR(0x87274) - table));
	__asm {
		push 0x10 // where the damage would be
		push 0
		push 1
		mov ecx, object
		call function
		add esp, 4
	}
}

TEST_CASE("The distances of NPCs are used as soon as they are changed, and 0 leaves those of the game")
{
	auto& settings = FLHookConfig::Get()->npcs;
	const FLHookConfig::NpcDistances before = settings;
	const auto getDistance = [&](float setting) {
		settings.visibilityDistance = setting;
		WriteSettingsToGame();
		return *reinterpret_cast<const float*>(SRV_ADDR(0x86AEC));
	};
	const float distanceOfGame = getDistance(0);
	CHECK(distanceOfGame > 0);
	CHECK(getDistance(100) == 100 * 100);
	CHECK(getDistance(0) == distanceOfGame);
	settings = before;
	WriteSettingsToGame();
}

/**
 * @brief Finds the list of characters that a player gets when they log in.
 * @param player The player, who is offline before and after this.
 * @return The packet, or nothing if the server has not sent the list or has kicked the player.
 */
static std::string LogInForCharacterList(Player& player)
{
	constexpr ushort CHARACTER_LIST = 0x203;
	std::string list;
	player.ComeBack();
	for (const auto& packet : FakeNetwork::TakePackets(player.client))
	{
		if (*reinterpret_cast<const ushort*>(packet.data()) == CHARACTER_LIST)
			list.assign(reinterpret_cast<const char*>(packet.data()), packet.size());
	}
	if (!IsOnline(player))
		return "";
	player.Leave();
	return list;
}

/**
 * @brief Changes the file of a character who is offline.
 * @param path The file.
 * @param descriptionLength The number of letters in the description.
 * @param items The number of guns in the cargo. Each has its own place in the list.
 */
static void ChangeCharacter(const std::string& path, size_t descriptionLength, size_t items)
{
	FlcDecodeFile(path.c_str(), path.c_str());
	std::ifstream input(path);
	std::string content = "[Player]\ndescription = ";
	for (size_t i = 0; i < descriptionLength; i++)
		content += "0041";
	content += "\n";
	for (size_t i = 0; i < items; i++)
		content += "cargo = li_gun01_mark01, 1, , , 0\n";

	for (std::string line; std::getline(input, line);)
	{
		if (line != "[Player]" && !line.starts_with("description") && !line.starts_with("cargo"))
			content += line + "\n";
	}
	input.close();
	std::ofstream(path) << content;
}

TEST_CASE("Players can log in wherever their list of characters goes over the end of the small buffer")
{
	constexpr size_t SMALL_BUFFER = 10240;
	constexpr size_t DESCRIPTION_LENGTH = 20;
	Player anna(L"Anna");
	anna.CreateCharacter(L"Berta");
	const auto* account = Players.FindAccountFromClientID(anna.client);
	std::string first = Hk::Client::GetCharFilePath(account, L"Anna");
	std::string second = Hk::Client::GetCharFilePath(account, L"Berta");
	anna.Leave();

	const auto findName = [](const std::string& list, std::wstring_view name) {
		return list.find(std::string_view(reinterpret_cast<const char*>(name.data()), name.size() * sizeof(wchar_t)));
	};
	const auto list = LogInForCharacterList(anna);
	REQUIRE(!list.empty());
	std::wstring_view secondName = L"Berta";
	if (findName(list, L"Berta") < findName(list, L"Anna"))
	{
		std::swap(first, second);
		secondName = L"Anna";
	}
	ChangeCharacter(second, DESCRIPTION_LENGTH, 0);

	// The first character moves the second one: roughly with guns, and by single letters with the description
	const auto findSecond = [&](size_t letters, size_t items) {
		ChangeCharacter(first, letters, items);
		return findName(LogInForCharacterList(anna), secondName);
	};
	const size_t start = findSecond(0, 0);
	const size_t itemSize = findSecond(0, 1) - start;
	REQUIRE(start < SMALL_BUFFER);
	REQUIRE(itemSize < 100);

	const size_t items = (SMALL_BUFFER - 100 - start) / itemSize;
	for (size_t letters = 0; letters < 100; letters++)
	{
		CAPTURE(letters);
		CHECK(findSecond(letters, items) == start + items * itemSize + letters * sizeof(wchar_t));
	}
}

TEST_CASE("Characters are saved a minute after they have dropped cargo")
{
	const Player anna(L"Anna");
	RunAsAdmin(L"addcargo Anna commodity_gold 2");
	anna.Launch();
	const auto isSaved = [file = Hk::Client::GetCharFilePath(Players.FindAccountFromClientID(anna.client), L"Anna")](uint seconds) {
		const auto longAgo = std::filesystem::file_time_type::clock::now() - std::chrono::hours(1);
		std::filesystem::last_write_time(file, longAgo);
		const auto before = std::filesystem::last_write_time(file);
		Wait(seconds);
		return std::filesystem::last_write_time(file) != before;
	};
	CHECK(!isSaved(65));

	int space = 0;
	const auto cargo = Hk::Player::EnumCargo(anna.client, space).value();
	const auto gold = std::ranges::find(cargo, CreateID("commodity_gold"), &CargoInfo::archId);
	REQUIRE(gold != cargo.end());
	GetServer().JettisonCargo(anna.client, {GetShip(anna), gold->id, 1});
	CHECK(!isSaved(55));
	CHECK(isSaved(10));
	CHECK(!isSaved(65));
}
