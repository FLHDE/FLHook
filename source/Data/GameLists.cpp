#include "Data/GameLists.hpp"

/** @brief What to read from the files that freelancer.ini lists under a name. Without headers, everything that has a nickname is read. */
struct Source
{
	const char* files;
	GameList list;
	std::initializer_list<const char*> headers;
};

static const Source SOURCES[] = {
    {"universe", GameList::Bases, {"Base"}},
    {"universe", GameList::Systems, {"system"}},
    {"ships", GameList::Ships, {"Ship"}},
    {"loadouts", GameList::Loadouts, {"Loadout"}},
    {"equipment", GameList::Equipment, {}},
    {"goods", GameList::Goods, {"Good"}},
    {"solar", GameList::SolarArchetypes, {"Solar"}},
    {"sounds", GameList::Sounds, {"Sound"}},
    {"bodyparts", GameList::BodyParts, {"Body", "Head", "LeftHand", "RightHand", "Accessory"}},
};

/** @brief Reads the things in a file of the game. */
void GameLists::ReadFile(const std::string& path, GameList list, std::initializer_list<const char*> headers)
{
	INI_Reader ini;
	if (!ini.open(path.c_str(), false))
		return;

	while (ini.read_header())
	{
		if (headers.begin() != headers.end() && std::ranges::none_of(headers, [&ini](const char* header) { return ini.is_header(header); }))
			continue;

		GameListItem item;
		std::string shipOfLoadout;
		std::string category;
		while (ini.read_value())
		{
			if (ini.is_value("nickname"))
				item.nickname = ini.get_value_string();
			else if (ini.is_value("ids_name") || ini.is_value("strid_name"))
				item.name = Trim(Hk::Message::GetWStringFromIdS(ini.get_value_int(0))); // a few names are only a space
			else if (list == GameList::Loadouts && ini.is_value("archetype"))
				shipOfLoadout = ini.get_value_string();
			else if (list == GameList::Goods && ini.is_value("category"))
				category = ini.get_value_string();
		}

		// Ships are goods as well, but they can't be in a cargo hold
		if (item.nickname.empty() || _stricmp(category.c_str(), "ship") == 0 || _stricmp(category.c_str(), "shiphull") == 0)
			continue;

		if (!shipOfLoadout.empty())
			item.name = ToWide(shipOfLoadout); // Finish replaces it with the name of the ship
		Get(list).push_back(std::move(item));
	}
	ini.close();
}

/** @brief Reads the file of a system, which has many zones and objects. */
void GameLists::ReadSystem(const std::string& path)
{
	INI_Reader ini;
	if (!ini.open(path.c_str(), false))
		return;

	std::set<std::string> withAsteroids;
	std::vector<GameListItem> zones;
	while (ini.read_header())
	{
		const bool isZone = ini.is_header("Zone");
		const bool isObject = ini.is_header("Object");
		const bool isAsteroids = ini.is_header("Asteroids");
		GameListItem item;
		bool isJump = false;
		while (ini.read_value())
		{
			if (isAsteroids && ini.is_value("zone"))
				withAsteroids.insert(ToLower(std::string(ini.get_value_string())));
			else if (!isZone && !isObject)
				continue;
			else if (ini.is_value("nickname"))
				item.nickname = ini.get_value_string();
			else if (ini.is_value("ids_name"))
				item.name = Trim(Hk::Message::GetWStringFromIdS(ini.get_value_int(0)));
			else if (ini.is_value("goto"))
				isJump = true;
		}
		if (isZone)
			zones.push_back(std::move(item));
		else if (isJump)
			Get(GameList::Jumps).push_back(std::move(item));
	}
	ini.close();
	std::ranges::copy_if(zones, std::back_inserter(Get(GameList::AsteroidFields)), [&withAsteroids](const auto& zone) {
		return withAsteroids.contains(ToLower(zone.nickname));
	});
}

/** @brief Reads the files of all systems. */
void GameLists::ReadSystems(const std::string& folder)
{
	INI_Reader ini;
	if (!ini.open((folder + "\\universe\\universe.ini").c_str(), false))
		return;

	std::vector<std::string> systems;
	while (ini.read_header())
	{
		while (ini.read_value())
		{
			if (ini.is_header("system") && ini.is_value("file"))
				systems.emplace_back(ini.get_value_string());
		}
	}
	ini.close();

	for (const auto& system : systems)
		ReadSystem(std::format("{}\\universe\\{}", folder, system));
}

/** @brief Reads all files that are in freelancer.ini. */
void GameLists::ReadFiles()
{
	INI_Reader ini;
	if (!ini.open("freelancer.ini", false))
		return;

	std::string folder = "..\\data";
	std::vector<std::pair<const Source*, std::string>> files;
	while (ini.read_header())
	{
		const bool isData = ini.is_header("Data");
		while (ini.read_value())
		{
			if (ini.is_value("data path"))
				folder = ini.get_value_string();
			for (const auto& source : SOURCES)
			{
				if (isData && ini.is_value(source.files))
					files.emplace_back(&source, ini.get_value_string());
			}
		}
	}
	ini.close();

	for (const auto& [source, file] : files)
		ReadFile(std::format("{}\\{}", folder, file), source->list, source->headers);
	ReadFile(folder + "\\initialworld.ini", GameList::Factions, {"Group"});
	ReadFile(folder + "\\missions\\pilots_population.ini", GameList::Pilots, {"Pilot"});
	ReadSystems(folder);

	constexpr uint FIRST_FORMATION_NAME = 197808;
	constexpr uint FORMATIONS = 29;
	for (uint i = 0; i < FORMATIONS; i++)
		Get(GameList::Formations).emplace_back(std::to_string(i + 1), Hk::Message::GetWStringFromIdS(FIRST_FORMATION_NAME + i));

	// The long descriptions in the infocards are not among these texts
	Hk::Message::ForEachString([this](uint id, const std::wstring& text) {
		if (id != 0) // which stands for no text
			Get(GameList::Texts).emplace_back(std::to_string(id), text);
	});
}

/**
 * @brief Gives things the name of what they belong to, if they have none of their own.
 * @param items The things.
 * @param others What they can belong to.
 * @param getOther Finds the nickname of what a thing belongs to.
 */
static void TakeNames(
    std::vector<GameListItem>& items, const std::vector<GameListItem>& others, const std::function<std::string(const GameListItem&)>& getOther)
{
	std::map<std::string, const std::wstring*> names;
	for (const auto& other : others)
		names[ToLower(other.nickname)] = &other.name;

	for (auto& item : items)
	{
		if (const auto name = names.find(ToLower(getOther(item))); name != names.end() && !name->second->empty())
			item.name = *name->second;
	}
}

/** @brief Finds the names that are missing, sorts the lists and removes what is there twice. */
void GameLists::Finish()
{
	// A loadout has the ship or solar that it is for in place of a name
	const auto getArchetype = [](const GameListItem& loadout) {
		return ToNarrow(loadout.name);
	};
	TakeNames(Get(GameList::Loadouts), Get(GameList::Ships), getArchetype);
	TakeNames(Get(GameList::Loadouts), Get(GameList::SolarArchetypes), getArchetype);
	TakeNames(Get(GameList::Goods), Get(GameList::Equipment), &GameListItem::nickname);

	for (auto& list : lists_)
	{
		std::ranges::sort(list, [](const auto& left, const auto& right) { return _stricmp(left.nickname.c_str(), right.nickname.c_str()) < 0; });
		const auto repeated =
		    std::ranges::unique(list, [](const auto& left, const auto& right) { return _stricmp(left.nickname.c_str(), right.nickname.c_str()) == 0; });
		list.erase(repeated.begin(), repeated.end());
		for (auto& item : list)
			item.id = CreateID(item.nickname.c_str());
	}
}

/** @brief Reads all lists. */
std::shared_ptr<const GameLists> GameLists::Read()
{
	auto lists = std::make_shared<GameLists>();
	lists->ReadFiles();
	lists->Finish();
	return lists;
}
