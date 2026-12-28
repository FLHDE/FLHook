#include "Missions.hpp"

#include <charconv>

/** @brief Reads what the server does not know itself, or does not tell: the formations, the kinds of NPCs, and how reputations change. */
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
		std::map<uint, Empathy> empathies; // by the faction
		bool areRead = false;
	};

	static GameFiles files;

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

	/** @brief Reads the formations. */
	static void ReadFormations()
	{
		std::vector<Vector>* places = nullptr;
		ReadFile("MISSIONS\\formations.ini", "Formation", [&places](INI_Reader& ini) {
			if (ini.is_value("nickname"))
				places = &files.formations[CreateID(ini.get_value_string(0))];
			else if (ini.is_value("pos") && places) // The place of a player, pl_pos, stays free
				places->push_back(ReadVector(ini));
		});
	}

	/** @brief Reads how difficult an NPC is. */
	std::optional<int> ReadLevel(std::string_view text)
	{
		if (text.starts_with('d') || text.starts_with('D'))
			text.remove_prefix(1);
		int level = 0;
		const auto result = std::from_chars(text.data(), text.data() + text.size(), level);
		return result.ec == std::errc() && result.ptr == text.data() + text.size() ? std::optional(level) : std::nullopt;
	}

	/** @brief Reads the kinds of NPCs. */
	static void ReadShips()
	{
		ShipDefinition* ship = nullptr;
		ReadFile("MISSIONS\\npcships.ini", "NPCShipArch", [&ship](INI_Reader& ini) {
			if (ini.is_value("nickname"))
				ship = &files.ships[CreateID(ini.get_value_string(0))];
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
				ship->level = ReadLevel(ini.get_value_string(0)).value_or(ship->level);
		});
	}

	/** @brief Reads how the reputation of players changes. */
	static void ReadEmpathies()
	{
		Empathy* empathy = nullptr;
		ReadFile("MISSIONS\\empathy.ini", "RepChangeEffects", [&empathy](INI_Reader& ini) {
			if (ini.is_value("group"))
				empathy = &files.empathies[CreateID(ini.get_value_string(0))];
			else if (!empathy)
				return;
			else if (ini.is_value("event"))
				empathy->events[ToLower(std::string(ini.get_value_string(0)))] = ini.get_value_float(1);
			else if (ini.is_value("empathy_rate"))
			{
				if (const auto faction = FindFaction(ini.get_value_string(0)))
					empathy->others[*faction] = ini.get_value_float(1);
			}
		});
	}

	/** @brief Reads the files of the game that the functions below need, if this has not happened yet. */
	void ReadGameFiles()
	{
		if (files.areRead)
			return;
		files.areRead = true;
		ReadFormations();
		ReadShips();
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

	/** @brief Finds the places of the ships in a formation of the game. */
	const std::vector<Vector>& GetFormation(uint formation)
	{
		return Find(files.formations, formation);
	}

	/** @brief Finds a kind of NPC of the game. */
	const ShipDefinition* GetShipOfGame(uint name)
	{
		const auto ship = files.ships.find(name);
		return ship != files.ships.end() ? &ship->second : nullptr;
	}

	/** @brief Finds how much an event changes the reputation with a faction in the game. */
	float GetReputationChange(const std::string& faction, const std::string& event)
	{
		const auto& events = Find(files.empathies, CreateID(faction.c_str())).events;
		const auto change = events.find(event);
		return change != events.end() ? change->second : 0;
	}

	/** @brief Changes the reputation of a player with a faction, and with its friends and enemies as well. */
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

		const auto group = FindFaction(faction);
		if (!group)
			return;
		adjust(*group, change);
		for (const auto& [other, rate] : Find(files.empathies, CreateID(faction.c_str())).others)
		{
			if (other != *group)
				adjust(other, change * rate);
		}
	}
} // namespace Plugins::Missions
