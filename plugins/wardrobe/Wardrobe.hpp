#pragma once
#include <FLHook.hpp>

namespace Plugins::Wardrobe
{
	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/wardrobe.json"; }

		std::map<std::string, std::string> heads = {{"br_bartender", "br_bartender_head"},
		    {"br_brighton", "br_brighton_head"},
		    {"br_captain", "br_captain_head"},
		    {"br_quigly", "br_quigly_head"},
		    {"br_sales", "br_sales_head"},
		    {"ge_male1", "ge_male1_head"},
		    {"ge_male2", "ge_male2_head"},
		    {"ge_male3", "ge_male3_head"},
		    {"ge_male4", "ge_male4_head"},
		    {"ge_male6", "ge_male6_head"},
		    {"ge_male7", "ge_male7_head"},
		    {"king", "li_scrote_head"},
		    {"ku_bartender", "ku_bartender_head"},
		    {"ku_captain", "ku_captain_head"},
		    {"ku_emperor", "ku_edo_head"},
		    {"ku_sales", "ku_sales_head"},
		    {"ku_tenji", "ku_tenji_head"},
		    {"li_captain", "li_captain_head"},
		    {"li_rockford", "li_rockford_head"},
		    {"li_sales", "li_sales_head"},
		    {"male1", "pl_male1_head"},
		    {"male2", "pl_male2_head"},
		    {"male3", "pl_male3_head"},
		    {"male4", "pl_male4_head"},
		    {"male5", "pl_male5_head"},
		    {"male6", "pl_male6_head"},
		    {"male7", "pl_male7_head"},
		    {"male8", "pl_male8_head"},
		    {"manhattan_bartender", "li_manhattan_bartender_head"},
		    {"pirate1", "pi_pirate1_head"},
		    {"pirate2", "pi_pirate2_head"},
		    {"pirate3", "pi_pirate3_head"},
		    {"pirate4", "pi_pirate3_head_hurt"},
		    {"pirate5", "pi_pirate5_head"},
		    {"rh_alaric", "rh_alaric_head"},
		    {"rh_bartender", "rh_bartender_head"},
		    {"rh_captain", "rh_captain_head"},
		    {"rh_deidrich", "rh_deidrich_head"},
		    {"rh_hassler", "rh_hassler_head"},
		    {"rh_reichman", "rh_reichman_head"},
		    {"rh_sales", "rh_sales_head"},
		    {"rh_wilham", "rh_wilham_head"},
		    {"sc_scientist1", "sc_scientist1_head"},
		    {"sc_scientist2", "sc_scientist2_head"},
		    {"sh_male", "sh_male1_head"},
		    {"sh_male2", "sh_male2_head"},
		    {"sh_male3", "sh_male3_head"},
		    {"sh_male4", "sh_male4_head"},
		    {"syd", "syd_head"},
		    {"tobias", "br_tobias_head"},
		    {"trent", "benchmark_male_head"}};
		SETTING(heads, "The heads that players can choose. They type the name in the chat, so it can't have spaces.", Pick(GameList::None, GameList::BodyParts),
		    Columns("Name", "Head"));

		std::map<std::string, std::string> bodies = {{"benchmark_male", "benchmark_male_body"},
		    {"br_male_elite", "br_male_elite_body"},
		    {"br_male_guard", "br_male_guard_body"},
		    {"br_quigly", "br_quigly_body"},
		    {"br_shipdealer", "br_shipdealer_body"},
		    {"journeyman", "pl_male1_journeyman_body"},
		    {"journeyman2", "pl_male3_journeyman_body"},
		    {"king", "li_scrote_body"},
		    {"ku_bartender", "ku_bartender_body"},
		    {"ku_emperor", "ku_edo_body"},
		    {"ku_male_elite", "ku_male_elite_body"},
		    {"ku_male_guard", "ku_male_guard_body"},
		    {"ku_shipdealer", "ku_shipdealer_body"},
		    {"li_bartender", "li_bartender_body"},
		    {"li_commtrader", "li_commtrader_body"},
		    {"li_male_elite", "li_male_elite_body"},
		    {"li_male_guard", "li_male_guard_body"},
		    {"li_shipdealer", "li_shipdealer_body"},
		    {"manhattan_bartender", "li_manhattan_bartender_body"},
		    {"orillion", "pi_orillion_body"},
		    {"peasant", "pl_male1_peasant_body"},
		    {"peasant2", "pl_male3_peasant_body"},
		    {"pirate1", "pi_pirate1_body"},
		    {"pirate2", "pi_pirate2_body"},
		    {"pirate3", "pi_pirate3_body"},
		    {"pirate5", "pi_pirate5_body"},
		    {"pirate6", "pi_pirate6_body"},
		    {"pirate7", "pi_pirate7_body"},
		    {"pirate8", "pi_pirate8_body"},
		    {"rh_bartender", "rh_bartender_body"},
		    {"rh_commtrader", "rh_commtrader_body"},
		    {"rh_deidrich", "rh_deidrich_body"},
		    {"rh_male_elite", "rh_male_elite_body"},
		    {"rh_reichman", "rh_reichman_body"},
		    {"rh_wilham", "rh_wilham_body"},
		    {"robot", "robot_body_a"},
		    {"robot2", "robot_body_b"},
		    {"robot3", "robot_body_c"},
		    {"robot4", "robot_body_d"},
		    {"robot5", "robot_body_e"},
		    {"scientist", "sc_scientist1_body"},
		    {"scientist2", "sc_scientist2_body"},
		    {"scientist3", "sc_scientist3_body"},
		    {"sh_male", "sh_male1_body"},
		    {"sh_male2", "sh_male2_body"},
		    {"sh_male3", "sh_male3_body"},
		    {"suit", "li_rockford_body"},
		    {"tobias", "br_tobias_body"},
		    {"trent", "pl_trent_body"},
		    {"walker", "li_tilton_body"},
		    {"worm", "worm"}};
		SETTING(bodies, "The bodies that players can choose, in the same way.", Pick(GameList::None, GameList::BodyParts), Columns("Name", "Body"));
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		ReturnCode returnCode = ReturnCode::Default;
		Config config;

		// The changes of players who have not left the server yet
		OfflineChanges offlineChanges;
	};
} // namespace Plugins::Wardrobe
