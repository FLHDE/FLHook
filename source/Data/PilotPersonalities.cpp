#include "Global.hpp"
#include "Helpers/Helpers.hpp"

/** @brief Reads how the pilots of the game fly and fight, so that plugins can give the same behaviour to their own NPCs. */
namespace Hk::Personalities
{
	using Pilot = pub::AI::Personality;
	using Names = std::initializer_list<std::string_view>;

	// The game stores the order of the targets as a list that ends with this type
	constexpr int END_OF_TARGETS = 12;

	/** @brief A job with the number of its targets. */
	struct Job : Pilot::JobStruct
	{
		uint targets = 0;
	};

	// All blocks of a kind by their nickname in lower case. blocks<Pilot> has the complete pilots.
	template<typename T>
	static std::map<std::string, T> blocks;

	/**
	 * @brief Reads a nickname.
	 * @param ini The open INI file.
	 * @return The nickname in lower case.
	 */
	static std::string GetName(INI_Reader& ini)
	{
		return ToLower(std::string(ini.get_value_string(0)));
	}

	/**
	 * @brief Reads a number.
	 * @param ini The open INI file.
	 * @param member Receives the number.
	 */
	static void Read(INI_Reader& ini, float& member)
	{
		member = ini.get_value_float(0);
	}

	/**
	 * @brief Reads a switch.
	 * @param ini The open INI file.
	 * @param member Receives the value.
	 */
	static void Read(INI_Reader& ini, bool& member)
	{
		member = ini.get_value_bool(0);
	}

	/**
	 * @brief Reads one of several names, e.g. "field_targeting = LOW_DENSITY".
	 * @param ini The open INI file.
	 * @param member Receives the position of the name. It stays as it is if there is no such name.
	 * @param names The possible names.
	 */
	static void Read(INI_Reader& ini, int& member, Names names)
	{
		if (const auto name = std::ranges::find(names, GetName(ini)); name != names.end())
			member = name - names.begin();
	}

	/**
	 * @brief Reads the weight of one of several names, e.g. "evade_break_style_weight = sideways, 1".
	 * @param ini The open INI file.
	 * @param weights Receives the weight at the position of the name.
	 * @param names The possible names.
	 */
	template<size_t count>
	static void Read(INI_Reader& ini, float (&weights)[count], Names names)
	{
		if (const auto name = std::ranges::find(names, GetName(ini)); name != names.end())
			weights[name - names.begin()] = ini.get_value_float(1);
	}

	/**
	 * @brief Reads several names, e.g. "GUNS | GUIDED".
	 * @param text The names with a line between them.
	 * @param names The possible names.
	 * @return The sum of the names. The first one stands for 1, the second for 2, the third for 4.
	 */
	static int GetFlags(std::string text, Names names)
	{
		std::erase(text, ' ');
		text = "|" + ToLower(text) + "|";

		int flags = 0;
		for (int flag = 1; const auto name : names)
		{
			if (text.find(std::format("|{}|", name)) != std::string::npos)
				flags |= flag;
			flag *= 2;
		}
		return flags;
	}

/**
 * @brief Reads a value if this line of the file has it.
 * @param name Its name in the file, which is also that of the member.
 */
#define READ(name)           \
	if (ini.is_value(#name)) \
	Read(ini, data.name)
/**
 * @brief The same for one of several names.
 * @param name The name of the value. The possible names follow.
 */
#define READ_NAME(name, ...) \
	if (ini.is_value(#name)) \
	Read(ini, data.name, {__VA_ARGS__})

#define DIRECTIONS "left", "right", "up", "down"
#define LEVELS "easiest", "easy", "equal", "hard", "hardest"

	/** @brief Reads one value about how a pilot dodges. */
	static void ReadValue(INI_Reader& ini, Pilot::EvadeDodgeUseStruct& data)
	{
		READ(evade_activate_range);
		READ_NAME(evade_dodge_style_weight, "waggle", "waggle_random", "slide", "corkscrew");
		READ(evade_dodge_cone_angle);
		READ(evade_dodge_cone_angle_variance_percent);
		READ(evade_dodge_waggle_axis_cone_angle);
		READ(evade_dodge_roll_angle);
		READ(evade_dodge_interval_time);
		READ(evade_dodge_interval_time_variance_percent);
		READ(evade_dodge_distance);
		READ(evade_dodge_time);
		READ(evade_dodge_slide_throttle);
		READ(evade_dodge_turn_throttle);
		READ(evade_dodge_corkscrew_turn_throttle);
		READ(evade_dodge_corkscrew_roll_throttle);
		READ(evade_dodge_corkscrew_roll_flip_direction);
		READ_NAME(evade_dodge_direction_weight, DIRECTIONS);
	}

	/** @brief Reads one value about how a pilot breaks away. */
	static void ReadValue(INI_Reader& ini, Pilot::EvadeBreakUseStruct& data)
	{
		READ(evade_break_time);
		READ(evade_break_interval_time);
		READ(evade_break_afterburner_delay);
		READ(evade_break_afterburner_delay_variance_percent);
		READ_NAME(evade_break_direction_weight, DIRECTIONS);
		READ(evade_break_roll_throttle);
		READ(evade_break_turn_throttle);
		READ_NAME(evade_break_style_weight, "sideways", "outrun", "reverse");
		READ(evade_break_attempt_reverse_time);
		READ(evade_break_reverse_distance);
	}

	/** @brief Reads one value about how a pilot flies towards the target. */
	static void ReadValue(INI_Reader& ini, Pilot::BuzzHeadTowardUseStruct& data)
	{
		READ(buzz_max_time_to_head_away);
		READ_NAME(buzz_head_toward_style_weight, "straight_to", "slide", "waggle");
		READ(buzz_min_distance_to_head_toward);
		READ(buzz_min_distance_to_head_toward_variance_percent);
		READ(buzz_head_toward_engine_throttle);
		READ(buzz_head_toward_turn_throttle);
		READ(buzz_head_toward_roll_throttle);
		READ(buzz_head_toward_roll_flip_direction);
		READ_NAME(buzz_dodge_direction_weight, DIRECTIONS);
		READ(buzz_dodge_turn_throttle);
		READ(buzz_dodge_cone_angle);
		READ(buzz_dodge_cone_angle_variance_percent);
		READ(buzz_dodge_waggle_axis_cone_angle);
		READ(buzz_dodge_roll_angle);
		READ(buzz_dodge_interval_time);
		READ(buzz_dodge_interval_time_variance_percent);
		READ(buzz_slide_throttle);
		READ(buzz_slide_interval_time);
		READ(buzz_slide_interval_time_variance_percent);
	}

	/** @brief Reads one value about how a pilot passes the target. */
	static void ReadValue(INI_Reader& ini, Pilot::BuzzPassByUseStruct& data)
	{
		READ_NAME(buzz_pass_by_style_weight, "straight_by", "break_away", "engine_kill");
		READ(buzz_distance_to_pass_by);
		READ(buzz_pass_by_time);
		READ(buzz_drop_bomb_on_pass_by);
		READ_NAME(buzz_break_direction_weight, DIRECTIONS);
		READ(buzz_break_direction_cone_angle);
		READ(buzz_break_turn_throttle);
		READ(buzz_pass_by_roll_throttle);
	}

	/** @brief Reads one value about how a pilot follows the target. */
	static void ReadValue(INI_Reader& ini, Pilot::TrailUseStruct& data)
	{
		READ(trail_lock_cone_angle);
		READ(trail_break_time);
		READ(trail_min_no_lock_time);
		READ(trail_break_roll_throttle);
		READ(trail_break_afterburner);
		READ(trail_max_turn_throttle);
		READ(trail_distance);
	}

	/** @brief Reads one value about how a pilot attacks large ships. */
	static void ReadValue(INI_Reader& ini, Pilot::StrafeUseStruct& data)
	{
		READ(strafe_run_away_distance);
		READ(strafe_attack_throttle);
		READ(strafe_turn_throttle);
	}

	/** @brief Reads one value about how a pilot turns the engine off to fight. */
	static void ReadValue(INI_Reader& ini, Pilot::EngineKillUseStruct& data)
	{
		READ(engine_kill_search_time);
		READ(engine_kill_face_time);
		READ(engine_kill_use_afterburner);
		READ(engine_kill_afterburner_time);
		READ(engine_kill_max_target_distance);
	}

	/** @brief Reads one value about how a pilot uses nanobots and shield batteries. */
	static void ReadValue(INI_Reader& ini, Pilot::RepairUseStruct& data)
	{
		READ(use_shield_repair_pre_delay);
		READ(use_shield_repair_at_damage_percent);
		READ(use_shield_repair_post_delay);
		READ(use_hull_repair_pre_delay);
		READ(use_hull_repair_at_damage_percent);
		READ(use_hull_repair_post_delay);
	}

	/** @brief Reads one value about how a pilot uses guns. */
	static void ReadValue(INI_Reader& ini, Pilot::GunUseStruct& data)
	{
		READ_NAME(fire_style, "multiple", "single");
		READ(gun_fire_interval_time);
		READ(gun_fire_interval_variance_percent);
		READ(gun_fire_burst_interval_time);
		READ(gun_fire_burst_interval_variance_percent);
		READ(gun_fire_no_burst_interval_time);
		READ(gun_fire_accuracy_cone_angle);
		READ(gun_fire_accuracy_power);
		READ(gun_fire_accuracy_power_npc);
		READ(gun_range_threshold);
		READ(gun_range_threshold_variance_percent);
		READ(gun_target_point_switch_time);
		READ(auto_turret_interval_time);
		READ(auto_turret_burst_interval_time);
		READ(auto_turret_no_burst_interval_time);
		READ(auto_turret_burst_interval_variance_percent);
	}

	/** @brief Reads one value about how a pilot uses mines. */
	static void ReadValue(INI_Reader& ini, Pilot::MineUseStruct& data)
	{
		READ(mine_launch_interval);
		READ(mine_launch_cone_angle);
		READ(mine_launch_range);
	}

	/** @brief Reads one value about how a pilot uses missiles. */
	static void ReadValue(INI_Reader& ini, Pilot::MissileUseStruct& data)
	{
		READ(missile_launch_range);
		READ(missile_launch_allow_out_of_range);
		READ(missile_launch_interval_time);
		READ(missile_launch_interval_variance_percent);
		READ(missile_launch_cone_angle);
		READ(anti_cruise_missile_min_distance);
		READ(anti_cruise_missile_max_distance);
		READ(anti_cruise_missile_pre_fire_delay);
		READ(anti_cruise_missile_interval_time);
	}

	/** @brief Reads one value about how a pilot reacts to damage. */
	static void ReadValue(INI_Reader& ini, Pilot::DamageReactionStruct& data)
	{
		READ(evade_break_damage_trigger_percent);
		READ(evade_dodge_more_damage_trigger_percent);
		READ(drop_mines_damage_trigger_percent);
		READ(drop_mines_damage_trigger_time);
		READ(engine_kill_face_damage_trigger_percent);
		READ(engine_kill_face_damage_trigger_time);
		READ(roll_damage_trigger_percent);
		READ(roll_damage_trigger_time);
		READ(afterburner_damage_trigger_percent);
		READ(afterburner_damage_trigger_time);
		READ(brake_reverse_damage_trigger_percent);
		READ(fire_missiles_damage_trigger_percent);
		READ(fire_missiles_damage_trigger_time);
		READ(fire_guns_damage_trigger_percent);
		READ(fire_guns_damage_trigger_time);
	}

	/** @brief Reads one value about how a pilot reacts to missiles. */
	static void ReadValue(INI_Reader& ini, Pilot::MissileReactionStruct& data)
	{
		READ(evade_break_missile_reaction_time);
		READ(evade_slide_missile_reaction_time);
		READ(evade_afterburn_missile_reaction_time);
		READ(evade_missile_distance);
	}

	/** @brief Reads one value about how a pilot uses countermeasures. */
	static void ReadValue(INI_Reader& ini, Pilot::CountermeasureUseStruct& data)
	{
		READ(countermeasure_active_time);
		READ(countermeasure_unactive_time);
	}

	/** @brief Reads one value about how a pilot flies in a formation. */
	static void ReadValue(INI_Reader& ini, Pilot::FormationUseStruct& data)
	{
		READ(force_attack_formation_active_time);
		READ(force_attack_formation_unactive_time);
		READ(break_formation_damage_trigger_percent);
		READ(break_formation_damage_trigger_time);
		READ(break_apart_formation_damage_trigger_percent);
		READ(break_apart_formation_damage_trigger_time);
		READ(break_formation_missile_reaction_time);
		READ(break_apart_formation_missile_reaction_time);
		READ(break_apart_formation_on_buzz_head_toward);
		READ(break_formation_on_buzz_head_toward_time);
		READ(regroup_formation_on_buzz_head_toward);
		READ(break_apart_formation_on_buzz_pass_by);
		READ(break_formation_on_buzz_pass_by_time);
		READ(regroup_formation_on_buzz_pass_by);
		READ(break_apart_formation_on_evade_dodge);
		READ(break_formation_on_evade_dodge_time);
		READ(regroup_formation_on_evade_dodge);
		READ(break_apart_formation_on_evade_break);
		READ(break_formation_on_evade_break_time);
		READ(regroup_formation_on_evade_break);
		READ_NAME(formation_exit_mode, "break_away_from_center", "break_away_from_center_afterburner", "brake_reverse", "outrun", "", "nothing");
		READ(formation_exit_top_turn_break_away_throttle);
		READ(formation_exit_roll_outrun_throttle);
		READ(formation_exit_max_time);
		READ(leader_makes_me_tougher);
	}

	/**
	 * @brief Reads one value about what a pilot attacks, and when the pilot flees. attack_subtarget_order is missing here, because the game only uses it with
	 * "anything", which is the default.
	 */
	static void ReadValue(INI_Reader& ini, Job& data)
	{
		READ_NAME(scene_toughness_threshold, LEVELS);
		READ_NAME(target_toughness_preference, LEVELS);
		READ(combat_drift_distance);
		READ(wait_for_leader_target);
		READ(maximum_leader_target_distance);
		READ_NAME(field_targeting, "never", "low_density", "high_density", "always");
		READ_NAME(loot_flee_threshold, LEVELS);
		READ_NAME(flee_scene_threat_style, LEVELS);
		READ(flee_when_hull_damaged_percent);
		READ(flee_when_leader_flees_style);
		READ(flee_no_weapons_style);
		READ(allow_player_targeting);
		READ(force_attack_formation);
		READ(force_attack_formation_used);

		// The most important target comes first: "attack_preference = freighter, 5000, GUNS | GUIDED | UNGUIDED"
		if (ini.is_value("attack_preference") && data.targets < END_OF_TARGETS)
		{
			auto& target = data.attack_order[data.targets];
			Read(ini,
			    target.type,
			    {"fighter",
			        "freighter",
			        "transport",
			        "gunboat",
			        "cruiser",
			        "capital",
			        "tradelane",
			        "jumpgate",
			        "weapons_platform",
			        "destroyable_depot",
			        "solar",
			        "anything"});
			target.distance = ini.get_value_float(1);
			target.flag = GetFlags(ini.get_value_string(2), {"guns", "guided", "unguided", "torpedo"});
			data.attack_order[++data.targets].type = END_OF_TARGETS;
		}

		if (ini.is_value("loot_preference"))
			data.loot_preference = GetName(ini) == "lt_all" ? 7 : GetFlags(ini.get_value_string(0), {"lt_commodities", "lt_equipment", "lt_potions"});
	}

	/**
	 * @brief Takes over a block that has been read before, if a value is about that.
	 * @param ini The open INI file.
	 * @param value The name of the value.
	 * @param member Receives the block.
	 */
	template<typename T>
	static void UseBlock(INI_Reader& ini, const char* value, auto& member)
	{
		if (!ini.is_value(value))
			return;

		if (const auto block = blocks<T>.find(GetName(ini)); block != blocks<T>.end())
			member = block->second; // NOLINT(cppcoreguidelines-slicing): only the loader needs the counter in Job
	}

	/**
	 * @brief Reads one value of a pilot.
	 * @param ini The open INI file.
	 * @param data The pilot.
	 */
	static void ReadValue(INI_Reader& ini, Pilot& data)
	{
		UseBlock<Pilot>(ini, "inherit", data); // always the first value, the others change what the pilot inherits
		UseBlock<Pilot::EvadeDodgeUseStruct>(ini, "evade_dodge_id", data.EvadeDodgeUse);
		UseBlock<Pilot::EvadeBreakUseStruct>(ini, "evade_break_id", data.EvadeBreakUse);
		UseBlock<Pilot::BuzzHeadTowardUseStruct>(ini, "buzz_head_toward_id", data.BuzzHeadTowardUse);
		UseBlock<Pilot::BuzzPassByUseStruct>(ini, "buzz_pass_by_id", data.BuzzPassByUse);
		UseBlock<Pilot::TrailUseStruct>(ini, "trail_id", data.TrailUse);
		UseBlock<Pilot::StrafeUseStruct>(ini, "strafe_id", data.StrafeUse);
		UseBlock<Pilot::EngineKillUseStruct>(ini, "engine_kill_id", data.EngineKillUse);
		UseBlock<Pilot::RepairUseStruct>(ini, "repair_id", data.RepairUse);
		UseBlock<Pilot::GunUseStruct>(ini, "gun_id", data.GunUse);
		UseBlock<Pilot::MineUseStruct>(ini, "mine_id", data.MineUse);
		UseBlock<Pilot::MissileUseStruct>(ini, "missile_id", data.MissileUse);
		UseBlock<Pilot::DamageReactionStruct>(ini, "damage_reaction_id", data.DamageReaction);
		UseBlock<Pilot::MissileReactionStruct>(ini, "missile_reaction_id", data.MissileReaction);
		UseBlock<Pilot::CountermeasureUseStruct>(ini, "countermeasure_id", data.CountermeasureUse);
		UseBlock<Pilot::FormationUseStruct>(ini, "formation_id", data.FormationUse);
		UseBlock<Job>(ini, "job_id", data.Job);
	}

	/**
	 * @brief Reads a block, which is a pilot or one part of how pilots behave.
	 * @param ini The open INI file.
	 */
	template<typename T>
	static void ReadBlock(INI_Reader& ini)
	{
		T data;
		std::string nickname;

		// The only value that the game leaves unset
		if constexpr (std::is_same_v<T, Job>)
			data.wait_for_leader_target = false;
		else if constexpr (std::is_same_v<T, Pilot>)
			data.Job.wait_for_leader_target = false;

		while (ini.read_value())
		{
			if (ini.is_value("nickname"))
				nickname = GetName(ini);
			else
				ReadValue(ini, data);
		}

		if (!nickname.empty())
			blocks<T>[nickname] = data;
	}

	/** @brief Reads the pilots of the game, which are how NPCs fly and fight. */
	void LoadPersonalities()
	{
		static const std::pair<const char*, void (*)(INI_Reader&)> readers[] = {
		    {"EvadeDodgeBlock", ReadBlock<Pilot::EvadeDodgeUseStruct>},
		    {"EvadeBreakBlock", ReadBlock<Pilot::EvadeBreakUseStruct>},
		    {"BuzzHeadTowardBlock", ReadBlock<Pilot::BuzzHeadTowardUseStruct>},
		    {"BuzzPassByBlock", ReadBlock<Pilot::BuzzPassByUseStruct>},
		    {"TrailBlock", ReadBlock<Pilot::TrailUseStruct>},
		    {"StrafeBlock", ReadBlock<Pilot::StrafeUseStruct>},
		    {"EngineKillBlock", ReadBlock<Pilot::EngineKillUseStruct>},
		    {"RepairBlock", ReadBlock<Pilot::RepairUseStruct>},
		    {"GunBlock", ReadBlock<Pilot::GunUseStruct>},
		    {"MineBlock", ReadBlock<Pilot::MineUseStruct>},
		    {"MissileBlock", ReadBlock<Pilot::MissileUseStruct>},
		    {"DamageReactionBlock", ReadBlock<Pilot::DamageReactionStruct>},
		    {"MissileReactionBlock", ReadBlock<Pilot::MissileReactionStruct>},
		    {"CountermeasureBlock", ReadBlock<Pilot::CountermeasureUseStruct>},
		    {"FormationBlock", ReadBlock<Pilot::FormationUseStruct>},
		    {"JobBlock", ReadBlock<Job>},
		    {"Pilot", ReadBlock<Pilot>},
		};

		INI_Reader ini;
		if (!ini.open(DataManager::Get()->GetPath("MISSIONS\\pilots_population.ini").c_str(), false))
		{
			Console::ConWarn("Unable to parse pilot_population");
			return;
		}

		Console::ConInfo("Parsing Pilot Population");

		while (ini.read_header())
		{
			for (const auto& [header, read] : readers)
			{
				if (ini.is_header(header))
				{
					read(ini);
					break;
				}
			}
		}

		Console::ConInfo(std::format("Parsed Pilot Population: {} personalities", blocks<Pilot>.size()));
	}

	/** @brief Finds a pilot of the game, which is how an NPC flies and fights. */
	cpp::result<Pilot, Error> GetPersonality(const std::string& pilotNickname)
	{
		const auto pilot = blocks<Pilot>.find(ToLower(pilotNickname));
		if (pilot == blocks<Pilot>.end())
		{
			return cpp::fail(Error::NicknameNotFound);
		}

		return pilot->second;
	}

	/** @brief Finds what a pilot does, for example whom it attacks first. */
	cpp::result<Pilot::JobStruct, Error> GetJob(const std::string& nickname)
	{
		const auto job = blocks<Job>.find(ToLower(nickname));
		if (job == blocks<Job>.end())
			return cpp::fail(Error::NicknameNotFound);

		return job->second; // NOLINT(cppcoreguidelines-slicing): only the loader needs the counter in Job
	}

	/** @brief Gives an NPC or a solar a pilot. */
	void SetPilot(uint spaceId, const std::string& pilotNickname, const std::string& stateGraph)
	{
		const auto personality = GetPersonality(pilotNickname);
		if (personality.has_error())
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("There is no pilot {}.", pilotNickname));
			return;
		}

		SetPersonality(spaceId, personality.value(), stateGraph);
	}

	/** @brief Decides how an NPC or a solar behaves. */
	void SetPersonality(uint spaceId, const pub::AI::Personality& personality, const std::string& stateGraph, pub::StateGraph::Type type)
	{
		pub::AI::SetPersonalityParams parameters;
		parameters.iStateGraph = pub::StateGraph::get_state_graph(stateGraph.c_str(), type);
		parameters.bStateId = true;
		parameters.pContentCallback = nullptr;
		parameters.pDirectiveCallback = nullptr;
		parameters.personality = personality;
		pub::AI::SubmitState(spaceId, &parameters);
	}
} // namespace Hk::Personalities
