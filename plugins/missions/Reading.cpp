#include "Missions.hpp"

#include <filesystem>
#include <fstream>

/** @brief Reads the mission files. */
namespace Plugins::Missions
{
	/** @brief A part of a file, for example [Trigger]. */
	struct Section final
	{
		int number = 0;   // of its first line
		std::string name; // in lower case
		std::vector<Line> lines;
	};

	/**
	 * @brief Takes a line apart.
	 * @param number Its number.
	 * @param text The line, without comments.
	 * @return The line.
	 */
	static Line ReadLine(int number, const std::string& text)
	{
		Line line;
		line.number = number;
		const size_t equals = text.find('=');
		line.key = ToLower(Trim(text.substr(0, equals)));
		if (equals == std::string::npos)
			return line;

		line.text = Trim(text.substr(equals + 1));
		std::istringstream values(line.text);
		for (std::string value; std::getline(values, value, ',');)
			line.values.push_back(Trim(value));
		while (!line.values.empty() && line.values.back().empty()) // for example after "archetype ="
			line.values.pop_back();
		return line;
	}

	/**
	 * @brief Reads a file.
	 * @param path The file.
	 * @param notes Receives the mistakes.
	 * @return Its sections.
	 */
	static std::vector<Section> ReadSections(const std::filesystem::path& path, Notes& notes)
	{
		std::vector<Section> sections;
		std::ifstream file(path);
		int number = 0;
		for (std::string text; std::getline(file, text);)
		{
			number++;
			text = Trim(text.substr(0, text.find(';')));
			if (text.empty())
				continue;
			if (text.starts_with('['))
				sections.push_back({number, ToLower(Trim(text.substr(1, text.find(']') - 1))), {}});
			else if (sections.empty())
				notes.AddMistake(number, "this is not in a section.");
			else
				sections.back().lines.push_back(ReadLine(number, text));
		}
		return sections;
	}

	using LineReaders = std::map<std::string, std::function<void(Values&)>>;

	/**
	 * @brief Reads the lines of a section.
	 * @param section The section.
	 * @param notes Receives the mistakes.
	 * @param readers What each line does, by its key in lower case.
	 * @return The nickname, which every section has to have.
	 */
	static std::string ReadLines(const Section& section, Notes& notes, const LineReaders& readers)
	{
		std::string nickname;
		for (const auto& line : section.lines)
		{
			Values values(line, notes);
			if (line.key == "nickname")
				nickname = values.ReadText();
			else if (const auto reader = readers.find(line.key); reader != readers.end())
				reader->second(values);
			else
				values.AddMistake(std::format("'{}' does not belong into [{}].", line.key, section.name));
		}
		if (nickname.empty())
			notes.AddMistake(section.number, "the nickname is missing.");
		return nickname;
	}

	/**
	 * @brief Adds a part to a mission.
	 * @param parts All parts of this kind.
	 * @param section The section that it comes from.
	 * @param notes Receives the mistakes.
	 * @param nickname Its nickname.
	 * @param part The part.
	 */
	template<typename T>
	static void AddPart(std::map<uint, T>& parts, const Section& section, Notes& notes, const std::string& nickname, const T& part)
	{
		if (!nickname.empty() && !parts.try_emplace(CreateID(nickname.c_str()), part).second)
			notes.AddMistake(section.number, std::format("there is another [{}] with the name '{}'.", section.name, nickname));
	}

	/**
	 * @brief Reads the nickname of something, and checks whether it exists.
	 * @param values The values.
	 * @param what What it is.
	 * @param exists Checks its ID.
	 * @return The nickname, or an empty text if it does not exist.
	 */
	static std::string ReadKnown(Values& values, const char* what, const std::function<bool(const std::string&)>& exists)
	{
		const std::string name = values.ReadText();
		return !name.empty() && values.Check(exists(name), what, name) ? name : "";
	}

	/**
	 * @brief Reads the nickname of a faction.
	 * @param values The values.
	 * @return The nickname, or an empty text if there is no such faction.
	 */
	static std::string ReadFaction(Values& values)
	{
		return ReadKnown(values, "faction", [](const auto& nickname) { return FindFaction(nickname).has_value(); });
	}

	/**
	 * @brief Reads the nickname of a loadout.
	 * @param values The values.
	 * @return The loadout, or 0 if there is none.
	 */
	static uint ReadLoadout(Values& values)
	{
		const std::string loadout = ReadKnown(values, "loadout", IsLoadout);
		return loadout.empty() ? 0 : CreateID(loadout.c_str());
	}

	/**
	 * @brief Checks whether there is a pilot.
	 * @param pilot Its nickname.
	 * @return True if that is the case.
	 */
	static bool IsPilot(const std::string& pilot)
	{
		return Hk::Personalities::GetPersonality(pilot).has_value();
	}

	/**
	 * @brief Reads the beginning of a mission.
	 * @param section The section.
	 * @param notes Receives the mistakes.
	 * @return The mission.
	 */
	static Definition ReadMission(const Section& section, Notes& notes)
	{
		Definition mission;
		auto& offer = mission.offer;
		mission.nickname = ReadLines(section,
		    notes,
		    {
		        {"initstate", [&](Values& values) { mission.startsAtOnce = values.ReadOneOf<bool>({{"active", true}, {"inactive", false}}, false); }},
		        {"offer_type",
		            [&](Values& values) {
			            offer.type = values.ReadOneOf<uint>({{"destroyships", 1},
			                                                    {"destroyinstallation", 2},
			                                                    {"assassinate", 3},
			                                                    {"destroycontraband", 4},
			                                                    {"captureprisoner", 5},
			                                                    {"retrievecontraband", 6}},
			                0);
		            }},
		        {"offer_target_system", [&](Values& values) { offer.system = values.ReadSystem(); }},
		        {"offer_faction", [&](Values& values) { offer.faction = ReadFaction(values); }},
		        {"offer_title_id", [&](Values& values) { offer.title = values.ReadInteger(); }},
		        {"offer_description_id", [&](Values& values) { offer.description = values.ReadInteger(); }},
		        {"offer_reward", [&](Values& values) { offer.reward = values.ReadInteger(); }},
		        {"offer_ship_restriction",
		            [&](Values& values) {
			            const auto ships = values.ReadNames();
			            offer.ships.insert(ships.begin(), ships.end());
		            }},
		        {"offer_bases",
		            [&](Values& values) {
			            while (values.HasMore())
			            {
				            const std::string base = ReadKnown(values, "base", [](const auto& name) { return Universe::get_base(CreateID(name.c_str())); });
				            if (!base.empty())
					            offer.bases.insert(CreateID(base.c_str()));
			            }
		            }},
		        {"reoffer",
		            [&](Values& values) {
			            offer.reoffer = values.ReadOneOf<Reoffer>(
			                {{"never", Reoffer::Never}, {"always", Reoffer::Always}, {"onfail", Reoffer::OnFail}, {"onsuccess", Reoffer::OnSuccess}},
			                Reoffer::Never);
		            }},
		        {"reoffer_delay", [&](Values& values) { offer.reofferDelay = values.ReadNumber(); }},
		    });
		return mission;
	}

	/**
	 * @brief Creates the readers for the lines that solars and NPCs have in common.
	 * @param object The solar or NPC. It has to exist until all lines are read.
	 * @return The readers.
	 */
	template<typename T>
	static LineReaders GetCommonReaders(T& object)
	{
		return {
		    {"string_id", [&object](Values& values) { object.text = values.ReadInteger(); }},
		    {"system", [&object](Values& values) { object.place.system = values.ReadSystem(); }},
		    {"position", [&object](Values& values) { object.place.position = values.ReadVector(); }},
		    {"rotate", [&object](Values& values) { object.place.rotation = values.ReadVector(); }},
		    {"faction", [&object](Values& values) { object.faction = ReadFaction(values); }},
		    {"voice", [&object](Values& values) { object.voice = values.ReadOptionalName(); }},
		    {"space_costume", [&object](Values& values) { object.costume = values.ReadCostume(); }},
		    {"hitpoints", [&object](Values& values) { object.hitPoints = values.ReadInteger(-1); }},
		    {"label",
		        [&object](Values& values) {
			        const auto labels = values.ReadNames();
			        object.labels.insert(object.labels.end(), labels.begin(), labels.end());
		        }},
		};
	}

	/**
	 * @brief Reads a solar.
	 * @param section The section.
	 * @param mission The mission.
	 * @param notes Receives the mistakes.
	 */
	static void ReadSolar(const Section& section, Definition& mission, Notes& notes)
	{
		SolarDefinition solar;
		LineReaders readers = GetCommonReaders(solar);
		readers["archetype"] = [&](Values& values) {
			const auto name = ReadKnown(values, "solar", [](const auto& nickname) { return Archetype::GetSolar(CreateID(nickname.c_str())); });
			solar.archetype = name.empty() ? 0 : CreateID(name.c_str());
		};
		readers["loadout"] = [&](Values& values) {
			solar.loadout = ReadLoadout(values);
		};
		readers["base"] = [&](Values& values) {
			const auto name = ReadKnown(values, "base", [](const auto& nickname) { return Universe::get_base(CreateID(nickname.c_str())); });
			solar.base = name.empty() ? 0 : CreateID(name.c_str());
		};
		readers["pilot"] = [&](Values& values) {
			solar.pilot = ReadKnown(values, "pilot", IsPilot);
		};
		solar.nickname = ReadLines(section, notes, readers);
		if (!solar.archetype || !solar.place.system)
			notes.AddMistake(section.number, "this solar can't be created, because it needs an archetype and a system.");
		AddPart(mission.solars, section, notes, solar.nickname, solar);
	}

	/**
	 * @brief Reads a kind of NPC.
	 * @param section The section.
	 * @param mission The mission.
	 * @param notes Receives the mistakes.
	 */
	static void ReadShip(const Section& section, Definition& mission, Notes& notes)
	{
		ShipDefinition ship;
		const auto readArchetype = [&](Values& values) {
			const auto name = ReadKnown(values, "ship", [](const auto& nickname) { return Archetype::GetShip(CreateID(nickname.c_str())); });
			ship.archetype = name.empty() ? 0 : CreateID(name.c_str());
		};
		const auto nickname = ReadLines(section,
		    notes,
		    {
		        {"archetype", readArchetype},
		        {"ship_archetype", readArchetype}, // the game calls it like this
		        {"loadout", [&](Values& values) { ship.loadout = ReadLoadout(values); }},
		        {"state_graph", [&](Values& values) { ship.stateGraph = values.ReadText(); }},
		        {"pilot", [&](Values& values) { ship.pilot = ReadKnown(values, "pilot", IsPilot); }},
		        {"level",
		            [&](Values& values) {
			            const std::string text = values.ReadText();
			            if (const auto level = ReadLevel(text))
				            ship.level = std::clamp(*level, 0, 255);
			            else
				            values.AddMistake(std::format("'{}' is not a level. It is a number, or a number after a d, for example d5.", text));
		            }},
		    });
		if (!ship.archetype || ship.pilot.empty())
			notes.AddMistake(section.number, "ships of this kind can't be created, because it needs an archetype and a pilot.");
		AddPart(mission.ships, section, notes, nickname, ship);
	}

	/**
	 * @brief Reads an NPC.
	 * @param section The section.
	 * @param mission The mission.
	 * @param notes Receives the mistakes.
	 */
	static void ReadNpc(const Section& section, Definition& mission, Notes& notes)
	{
		NpcDefinition npc;
		LineReaders readers = GetCommonReaders(npc);
		readers["use_ship_ids"] = [&](Values& values) {
			npc.hasNameOfShip = values.ReadFlag();
		};
		readers["npc_ship"] = [&](Values& values) {
			const auto name = ReadKnown(values, "[NpcShipArch]", [&mission](const auto& nickname) {
				const auto* ship = FindShipDefinition(mission, CreateID(nickname.c_str()));
				return ship && ship->archetype && !ship->pilot.empty();
			});
			npc.ship = name.empty() ? 0 : CreateID(name.c_str());
		};
		readers["pilot_job"] = [&](Values& values) {
			npc.job = ReadKnown(values, "[JobBlock]", [](const auto& nickname) { return Hk::Personalities::GetJob(nickname).has_value(); });
		};
		readers["arrival_obj"] = [&](Values& values) {
			npc.origin = values.ReadOptionalName();
		};
		const auto nickname = ReadLines(section, notes, readers);
		if (!npc.ship || !npc.place.system)
			notes.AddMistake(section.number, "this NPC can't be created, because it needs an npc_ship and a system.");
		AddPart(mission.npcs, section, notes, nickname, npc);
	}

	/**
	 * @brief Reads a formation.
	 * @param section The section.
	 * @param mission The mission.
	 * @param notes Receives the mistakes.
	 */
	static void ReadFormation(const Section& section, Definition& mission, Notes& notes)
	{
		FormationDefinition formation;
		const auto getPlace = [&formation]() -> Place& {
			return formation.place ? *formation.place : formation.place.emplace();
		};
		const auto nickname = ReadLines(section,
		    notes,
		    {
		        {"formation",
		            [&](Values& values) {
			            const auto name =
			                ReadKnown(values, "formation", [](const auto& nickname) { return !GetFormation(CreateID(nickname.c_str())).empty(); });
			            formation.formation = name.empty() ? 0 : CreateID(name.c_str());
		            }},
		        {"ship", [&](Values& values) { formation.ships.push_back(values.ReadPart(Part::Npc)); }},
		        {"position", [&](Values& values) { getPlace().position = values.ReadVector(); }},
		        {"rotate", [&](Values& values) { getPlace().rotation = values.ReadVector(); }},
		    });
		AddPart(mission.formations, section, notes, nickname, formation);
	}

	/**
	 * @brief Reads a list of orders.
	 * @param section The section.
	 * @param mission The mission.
	 * @param notes Receives the mistakes.
	 */
	static void ReadOrders(const Section& section, Definition& mission, Notes& notes)
	{
		std::string nickname;
		std::vector<Order> orders;
		for (const auto& line : section.lines)
		{
			Values values(line, notes);
			if (line.key == "nickname")
				nickname = values.ReadText();
			else if (const auto order = ReadOrder(line.key, values))
				orders.push_back(order);
		}
		if (nickname.empty())
			notes.AddMistake(section.number, "the nickname is missing.");
		AddPart(mission.orders, section, notes, nickname, orders);
	}

	/**
	 * @brief Reads a dialog.
	 * @param section The section.
	 * @param mission The mission.
	 * @param notes Receives the mistakes.
	 */
	static void ReadDialog(const Section& section, Definition& mission, Notes& notes)
	{
		std::map<uint, Speaker> speakers;
		std::vector<Comm> comms;
		const auto nickname = ReadLines(section,
		    notes,
		    {
		        {"ethersender",
		            [&](Values& values) {
			            const uint name = values.ReadName("the name of the sender");
			            Speaker speaker;
			            speaker.voice = values.ReadName("the voice");
			            speaker.text = values.ReadInteger();
			            speaker.costume = values.ReadCostume();
			            speakers[name] = speaker;
		            }},
		        {"line", [&](Values& values) { comms.push_back(ReadComm(values)); }},
		    });
		for (auto& comm : comms)
		{
			if (const auto speaker = speakers.find(comm.sender); speaker != speakers.end())
				comm.speaker = speaker->second;
		}
		AddPart(mission.dialogs, section, notes, nickname, comms);
	}

	/**
	 * @brief Reads a trigger.
	 * @param section The section.
	 * @param mission The mission.
	 * @param notes Receives the mistakes.
	 */
	static void ReadTrigger(const Section& section, Definition& mission, Notes& notes)
	{
		// A condition or an action with a mistake is left out, because it could do something else than it should
		const auto readCorrectly = [&notes](const auto& read, const std::string& name, Values& values) {
			const size_t mistakes = notes.mistakes.size();
			const auto result = read(name, values);
			return notes.mistakes.size() == mistakes ? result : nullptr;
		};

		Trigger trigger;
		int conditions = 0;
		for (const auto& line : section.lines)
		{
			Values values(line, notes);
			if (line.key == "nickname")
				trigger.nickname = values.ReadText();
			else if (line.key == "initstate")
				trigger.isActiveAtStart = values.ReadOneOf<bool>({{"active", true}, {"inactive", false}}, false);
			else if (line.key == "repeatable")
				trigger.repetition = values.ReadOneOf<Repetition>({{"off", Repetition::Off},
				                                                      {"auto", Repetition::Auto},
				                                                      {"manual", Repetition::Manual},
				                                                      {"false", Repetition::Off},
				                                                      {"true", Repetition::Auto}},
				    Repetition::Off);
			else if (line.key.starts_with("cnd_"))
			{
				if (conditions++ == 0)
					trigger.condition = readCorrectly(ReadCondition, line.key.substr(4), values);
				else
					values.AddMistake("a trigger can only have one condition.");
			}
			else if (line.key.starts_with("act_"))
			{
				if (const auto action = readCorrectly(ReadAction, line.key.substr(4), values))
					trigger.actions.push_back(action);
			}
			else
				values.AddMistake(std::format("'{}' does not belong into [trigger].", line.key));
		}

		if (conditions == 0)
		{
			const Line line;
			Values nothing(line, notes);
			trigger.condition = ReadCondition("true", nothing);
		}
		if (trigger.nickname.empty())
			notes.AddMistake(section.number, "the nickname is missing.");
		else
			mission.triggersInOrder.push_back(CreateID(trigger.nickname.c_str()));
		AddPart(mission.triggers, section, notes, trigger.nickname, trigger);
	}

	/**
	 * @brief Checks whether all names that a mission uses belong to something.
	 * @param mission The mission.
	 * @param notes Has the names, and receives the mistakes.
	 */
	static void CheckReferences(const Definition& mission, Notes& notes)
	{
		const auto check = [&notes](const Notes::Reference& reference, const auto& parts, const char* what) {
			if (reference.name.empty())
				notes.AddMistake(reference.line, std::format("the name of the {} is missing.", what));
			else if (!parts.contains(CreateID(reference.name.c_str())))
				notes.AddMistake(reference.line, std::format("the mission has no {} with the name '{}'.", what, reference.name));
		};
		for (const auto& reference : notes.references)
		{
			switch (reference.part)
			{
				case Part::Trigger:
					check(reference, mission.triggers, "trigger");
					break;
				case Part::Solar:
					check(reference, mission.solars, "solar");
					break;
				case Part::Npc:
					check(reference, mission.npcs, "NPC");
					break;
				case Part::Formation:
					check(reference, mission.formations, "formation");
					break;
				case Part::Orders:
					check(reference, mission.orders, "ObjList");
					break;
				case Part::Dialog:
					check(reference, mission.dialogs, "dialog");
					break;
			}
		}
		notes.references.clear();
	}

	/**
	 * @brief Reads the missions of a file.
	 * @param path The file.
	 * @param missions Receives the missions.
	 * @param notes Receives the mistakes.
	 */
	static void ReadFile(const std::filesystem::path& path, std::list<Definition>& missions, Notes& notes)
	{
		using SectionReader = void (*)(const Section&, Definition&, Notes&);
		static const std::map<std::string, SectionReader> readers = {
		    {"msnsolar", ReadSolar},
		    {"npcshiparch", ReadShip},
		    {"msnnpc", ReadNpc},
		    {"msnformation", ReadFormation},
		    {"objlist", ReadOrders},
		    {"dialog", ReadDialog},
		    {"trigger", ReadTrigger},
		};

		const auto sections = ReadSections(path, notes);
		Definition* mission = nullptr;
		for (const auto& section : sections)
		{
			if (section.name == "mission")
			{
				if (mission)
					CheckReferences(*mission, notes);
				mission = &missions.emplace_back(ReadMission(section, notes));
				if (std::ranges::count_if(missions, [mission](const auto& other) { return _stricmp(other.nickname.c_str(), mission->nickname.c_str()) == 0; }) >
				    1)
					notes.AddMistake(section.number, std::format("there is another mission with the name '{}'.", mission->nickname));

				// NPCs can use a kind that comes later in the file, so these are read first
				for (const auto* next = &section + 1; next != sections.data() + sections.size() && next->name != "mission"; next++)
				{
					if (next->name == "npcshiparch")
						ReadShip(*next, *mission, notes);
				}
				continue;
			}
			const auto reader = readers.find(section.name);
			if (!mission)
				notes.AddMistake(section.number, "the file has to begin with [Mission].");
			else if (reader == readers.end())
				notes.AddMistake(section.number, std::format("there is no section [{}].", section.name));
			else if (reader->second != ReadShip)
				reader->second(section, *mission, notes);
		}
		if (mission)
			CheckReferences(*mission, notes);
	}

	/** @brief Reads all mission files. */
	std::list<Definition> ReadMissions(const std::string& folder)
	{
		std::list<Definition> missions;
		std::error_code error;
		std::vector<std::filesystem::path> files;
		for (const auto& entry : std::filesystem::directory_iterator(folder, error))
		{
			if (_stricmp(entry.path().extension().string().c_str(), ".ini") == 0)
				files.push_back(entry.path());
		}
		std::ranges::sort(files);
		if (!files.empty())
			ReadGameFiles();

		for (const auto& file : files)
		{
			Notes notes;
			ReadFile(file, missions, notes);
			for (const auto& mistake : notes.mistakes)
				Console::ConWarn(std::format("{}, {}", file.filename().string(), mistake));
		}
		return missions;
	}
} // namespace Plugins::Missions
