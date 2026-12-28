#include "Missions.hpp"

/** @brief Reads what the server does not know itself, or does not tell: the formations, the kinds of NPCs, and what the factions are like. */
namespace Plugins::Missions
{
	/** @brief How the reputation of a player changes. */
	struct Empathy final
	{
		std::map<std::string, float> events; // by their names in lower case
		std::map<uint, float> others;        // the part of a change that other factions make as well
	};

	/** @brief Everything that was read from the files of the game. */
	struct GameFiles final
	{
		std::map<uint, std::vector<Vector>> formations;
		std::map<uint, ShipDefinition> ships;
		std::map<uint, Pilots> pilots;     // by the faction
		std::map<uint, Empathy> empathies; // by the faction
	};

	static std::optional<GameFiles> files;

	/**
	 * @brief Reads all sections of one kind in a file of the game.
	 * @param file The file in the DATA folder.
	 * @param section The name of the sections.
	 * @param read Called for each line of these sections.
	 */
	static void ReadFile(const std::string& file, const char* section, const std::function<void(INI_Reader&)>& read)
	{
		INI_Reader ini;
		if (!ini.open(DataManager::Get()->GetPath(file).c_str(), false))
		{
			Console::ConWarn(std::format("The missions need the file {} of the game, but it can't be read.", file));
			return;
		}
		while (ini.read_header())
		{
			while (ini.is_header(section) && ini.read_value())
				read(ini);
		}
		ini.close();
	}

	/**
	 * @brief Reads a vector.
	 * @param ini The open file.
	 * @return The vector.
	 */
	static Vector ReadVector(INI_Reader& ini)
	{
		return {ini.get_value_float(0), ini.get_value_float(1), ini.get_value_float(2)};
	}

	/**
	 * @brief Reads the first and the last text for the names of pilots.
	 * @param ini The open file.
	 * @return The numbers of the texts.
	 */
	static std::pair<int, int> ReadRange(INI_Reader& ini)
	{
		return {ini.get_value_int(0), ini.get_value_int(1)};
	}

	/** @brief Reads the formations. */
	static void ReadFormations()
	{
		std::vector<Vector>* places = nullptr;
		ReadFile("MISSIONS\\formations.ini", "Formation", [&places](INI_Reader& ini) {
			if (ini.is_value("nickname"))
				places = &files->formations[CreateID(ini.get_value_string(0))];
			else if (ini.is_value("pos") && places) // The place of a player, pl_pos, stays free
				places->push_back(ReadVector(ini));
		});
	}

	/** @brief Reads the kinds of NPCs. */
	static void ReadShips()
	{
		ShipDefinition* ship = nullptr;
		ReadFile("MISSIONS\\npcships.ini", "NPCShipArch", [&ship](INI_Reader& ini) {
			if (ini.is_value("nickname"))
				ship = &files->ships[CreateID(ini.get_value_string(0))];
			else if (!ship)
				return;
			else if (ini.is_value("ship_archetype"))
				ship->archetype = CreateID(ini.get_value_string(0));
			else if (ini.is_value("loadout"))
				ship->loadout = CreateID(ini.get_value_string(0));
			else if (ini.is_value("pilot"))
				ship->pilot = ini.get_value_string(0);
			else if (ini.is_value("state_graph"))
				ship->stateGraph = ini.get_value_string(0);
			else if (ini.is_value("level"))
				ship->level = atoi(ini.get_value_string(0) + 1); // for example d5
		});
	}

	/**
	 * @brief Finds out whether a voice is the one of a woman. The names of the voices tell it, for example pilot_f_leg_f01a and pilot_f_mil_m02.
	 * @param voice The nickname of the voice.
	 * @return True if that is the case.
	 */
	static bool IsVoiceOfWoman(const std::string& voice)
	{
		const size_t end = voice.find_last_not_of("0123456789", voice.find_last_of("0123456789"));
		return end != std::string::npos && end > 0 && voice[end] == 'f' && voice[end - 1] == '_';
	}

	/**
	 * @brief Reads one of the looks that the pilots of a faction have.
	 * @param ini The open file.
	 * @param pilots Receives the look.
	 */
	static void ReadCostume(INI_Reader& ini, Pilots& pilots)
	{
		Costume costume {};
		costume.head = CreateID(ini.get_value_string(0));
		costume.body = CreateID(ini.get_value_string(1));
		bool isWoman = false;
		for (uint i = 0; i < ini.get_num_parameters(); i++)
		{
			const std::string part = ToLower(std::string(ini.get_value_string(i)));
			isWoman = isWoman || part.find("female") != std::string::npos;
			if (i >= 2 && !part.empty() && costume.accessories < static_cast<int>(std::size(costume.accessory)))
				costume.accessory[costume.accessories++] = CreateID(part.c_str());
		}
		(isWoman ? pilots.women : pilots.men).push_back(costume);
	}

	/** @brief Reads what the pilots of the factions are like. */
	static void ReadPilots()
	{
		Pilots* pilots = nullptr;
		ReadFile("MISSIONS\\faction_prop.ini", "FactionProps", [&pilots](INI_Reader& ini) {
			if (ini.is_value("affiliation"))
				pilots = &files->pilots[CreateID(ini.get_value_string(0))];
			else if (!pilots)
				return;
			else if (ini.is_value("voice"))
			{
				const std::string voice = ToLower(std::string(ini.get_value_string(0)));
				(IsVoiceOfWoman(voice) ? pilots->voicesOfWomen : pilots->voicesOfMen).push_back(CreateID(voice.c_str()));
			}
			else if (ini.is_value("space_costume"))
				ReadCostume(ini, *pilots);
			else if (ini.is_value("large_ship_desig"))
				pilots->nameOfLargeShips = ini.get_value_int(0);
			else if (ini.is_value("large_ship_names"))
				pilots->largeShips = ReadRange(ini);
			else if (ini.is_value("firstname_male"))
				pilots->namesOfMen = ReadRange(ini);
			else if (ini.is_value("firstname_female"))
				pilots->namesOfWomen = ReadRange(ini);
			else if (ini.is_value("lastname"))
				pilots->lastNames = ReadRange(ini);
		});
	}

	/** @brief Reads how the reputation of players changes. */
	static void ReadEmpathies()
	{
		Empathy* empathy = nullptr;
		ReadFile("MISSIONS\\empathy.ini", "RepChangeEffects", [&empathy](INI_Reader& ini) {
			if (ini.is_value("group"))
				empathy = &files->empathies[CreateID(ini.get_value_string(0))];
			else if (!empathy)
				return;
			else if (ini.is_value("event"))
				empathy->events[ToLower(std::string(ini.get_value_string(0)))] = ini.get_value_float(1);
			else if (ini.is_value("empathy_rate"))
			{
				uint faction = UINT_MAX;
				pub::Reputation::GetReputationGroup(faction, ini.get_value_string(0));
				if (faction != UINT_MAX)
					empathy->others[faction] = ini.get_value_float(1);
			}
		});
	}

	void ReadGameFiles()
	{
		if (files)
			return;
		files.emplace();
		ReadFormations();
		ReadShips();
		ReadPilots();
		ReadEmpathies();
	}

	/**
	 * @brief Finds something that was read from the files of the game.
	 * @param all Everything of this kind.
	 * @param name Its name.
	 * @return It, or something empty if there is no such name.
	 */
	template<typename T>
	static const T& Find(const std::map<uint, T>& all, uint name)
	{
		static const T nothing;
		const auto found = all.find(name);
		return found != all.end() ? found->second : nothing;
	}

	const std::vector<Vector>& GetFormation(uint formation)
	{
		return Find(files->formations, formation);
	}

	const ShipDefinition* GetShipOfGame(uint name)
	{
		const auto ship = files->ships.find(name);
		return ship != files->ships.end() ? &ship->second : nullptr;
	}

	const Pilots& GetPilots(const std::string& faction)
	{
		return Find(files->pilots, CreateID(faction.c_str()));
	}

	float GetReputationChange(const std::string& faction, const std::string& event)
	{
		const auto& events = Find(files->empathies, CreateID(faction.c_str())).events;
		const auto change = events.find(event);
		return change != events.end() ? change->second : 0;
	}

	void ChangeReputation(ClientId client, const std::string& faction, float change)
	{
		// A mission can't make a player a better friend or a worse enemy than this, but it does not touch what is beyond it already
		static constexpr float LIMIT = 0.9f;
		const int reputation = Players[client].iReputation;
		const auto adjust = [reputation](uint group, float difference) {
			float value = 0;
			if (difference == 0 || pub::Reputation::GetReputation(reputation, group, value) != 0)
				return;
			pub::Reputation::SetReputation(reputation, group, std::clamp(value + difference, std::min(value, -LIMIT), std::max(value, LIMIT)));
		};

		uint group = UINT_MAX;
		pub::Reputation::GetReputationGroup(group, faction.c_str());
		if (group == UINT_MAX)
			return;
		adjust(group, change);
		for (const auto& [other, rate] : Find(files->empathies, CreateID(faction.c_str())).others)
		{
			if (other != group)
				adjust(other, change * rate);
		}
	}
} // namespace Plugins::Missions
