#pragma once
#include <FLHook.hpp>
#include <spdlog/logger.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace Plugins::NPCControl
{
	/** @brief An NPC that can be created. */
	struct Npc final : Reflectable
	{
		Npc() = default;
		Npc(std::string ship, std::string loadout, std::string faction, uint nameId, std::string pilot, std::string behaviour, std::string voice,
		    std::string head, std::string body, std::string accessory, std::vector<std::string> hailLines = {})
		    : ship(std::move(ship)), loadout(std::move(loadout)), faction(std::move(faction)), nameId(nameId), secondNameId(0), pilot(std::move(pilot)),
		      behaviour(std::move(behaviour)), voice(std::move(voice)), head(std::move(head)), body(std::move(body)), accessory(std::move(accessory)),
		      hailLines(std::move(hailLines))
		{
		}

		std::string ship = "ge_fighter";
		std::string loadout = "MP_ge_fighter";
		std::string faction = "li_n_grp";
		uint nameId = 197808;
		uint secondNameId = 197809;
		std::string pilot = "pilot_pirate_ace";
		std::string behaviour = "FIGHTER";
		std::string voice = "pilot_f_leg_f01a";
		std::string head = "li_newscaster_head_gen_hat";
		std::string body = "pl_female1_journeyman_body";
		std::string accessory = "comm_br_darcy_female";
		std::vector<std::string> hailLines;
	};

	/** @brief NPCs that are created together. */
	struct Fleet final : Reflectable
	{
		std::map<std::wstring, int> npcs = {{L"example", 5}};
	};

	/** @brief An NPC that is created when the server starts. */
	struct StartupNpc final : Reflectable
	{
		std::wstring npc = L"example";
		std::string system = "li01";
		Vector position = {-33367, 120, -28810};
		Vector rotation = {0, 0, 0};
		float chance = 0;
	};

	/** @brief The settings of the plugin. */
	struct Config final : Reflectable
	{
		std::string File() override { return "config/npc_control.json"; }

		// The ones after the first are the enemies in the example of Wave Defence. Some of them are from the story of the game.
		// clang-format off
		std::map<std::wstring, Npc> npcs = {
		    {L"example", Npc()},
		    {L"ashcroft", {"pi_elite", "MSN02_Ashcroft", "fc_lr_grp", 216206, "pilot_pirate_ace", "FIGHTER",
		        "ashcroft_voice_m02", "pi_pirate4_head", "pi_pirate8_body", "comm_rh_alaric", {"DX_M02_0880_ASHCROFT", "DX_M02_0900_ASHCROFT"}}},
		    {L"rogue", {"pi_fighter", "fc_lr_pi_fighter_loadout01", "fc_lr_grp", 328922, "pilot_pirate_med", "FIGHTER",
		        "pilot_f_ill_m01", "pi_pirate1_head", "pi_pirate8_body", "comm_br_darcy"}},
		    {L"hovis", {"bw_fighter", "MSN06_Dexter", "gd_im_grp", 216600, "pilot_company_ace", "FIGHTER",
		        "dexter", "rh_hassler_head", "pi_pirate1_body", "comm_br_guard", {"DX_M06_0110B_DEXTER", "DX_M06_0240_DEXTER"}}},
		    {L"zoner", {"bw_fighter", "MSN06_Dexter_Escort", "gd_z_grp", 328927, "pilot_company_hard", "FIGHTER",
		        "pilot_f_ill_m02", "pl_male5_head", "pl_male1_peasant_body", "comm_br_elite"}},
		    {L"agent", {"rh_elite", "MSN10_Rheinland_Heavy_Ace", "rh_n_grp", 216706, "pilot_military_ace", "FIGHTER",
		        "botzler", "rh_hassler_head", "rh_male_elite_body", "comm_rh_reichman", {"DX_M07_0180_RH_AGENT_01", "DX_M07_0440_RH_AGENT_01"}}},
		    {L"rheinland", {"rh_elite", "rh_n_rh_elite_loadout01", "rh_n_grp", 328887, "pilot_military_hard", "FIGHTER",
		        "pilot_f_mil_m02", "rh_bartender_head", "rh_male_elite_body", "comm_rh_reichman"}},
		    {L"walker", {"li_cruiser", "MSN03_Walker", "li_n_grp", 216302, "cruiser_default", "CRUISER",
		        "walker", "br_captain_head", "li_tilton_body", "prop_neuralnet_b", {"DX_M11_0825_WALKER"}}},
		    {L"navy", {"li_elite", "li_n_li_elite_loadout01", "li_n_grp", 328880, "pilot_military_hard", "FIGHTER",
		        "pilot_f_mil_m01", "li_captain_head", "li_male_elite_body", "comm_ge_generic2"}},
		    {L"donau", {"rh_cruiser", "rh_cruiser", "rh_n_grp", 216001, "cruiser_default", "CRUISER",
		        "donau_voice_m01a", "rh_captain_head", "rh_male_elite_body", "prop_neuralnet_D", {"DX_M01_0210_DONAU"}}},
		    {L"gunboat", {"rh_gunboat", "rh_n_rh_gunboat_loadout01", "rh_n_grp", 216613, "gunboat_default", "GUNBOAT",
		        "rheinlander", "rh_bartender_head", "rh_male_elite_body", "prop_neuralnet_D", {"DX_M06_0331_RHEINLANDER"}}},
		};
		// clang-format on
		std::map<std::wstring, Fleet> fleets = {{L"example", Fleet()}};
		std::vector<StartupNpc> startupNpcs = {StartupNpc()};
		std::vector<uint> randomNameIds = {197808};
	};

	/** @brief Lets other plugins create NPCs. */
	class NpcCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "NPC Control";
		explicit NpcCommunicator(const std::string& plug);

		/**
		 * @brief Creates an NPC. See CreateNPC in NPCControl.cpp.
		 * @param name The name of the NPC in the settings.
		 * @param position The position.
		 * @param rotation The orientation.
		 * @param systemId The system.
		 * @param varyPosition Whether it can be a bit away from the position.
		 * @return The ID of its ship, or 0 if it is not possible.
		 */
		uint PluginCall(CreateNpc, const std::wstring& name, Vector position, const Matrix& rotation, SystemId systemId, bool varyPosition);

		/**
		 * @brief Lets an NPC say something on the radio. See SayToPlayer in NPCControl.cpp.
		 * @param name The name of the NPC in the settings.
		 * @param line The nickname of what it says.
		 * @param client The player who hears it.
		 */
		void PluginCall(Say, const std::wstring& name, const std::string& line, ClientId client);
	};

	/** @brief What the plugin keeps while it runs. */
	struct Global final
	{
		Config config;
		ReturnCode returnCode = ReturnCode::Default;
		std::map<uint, Npc> spawnedNpcs; // by the ship, with the settings from when it was created
		std::map<uint, uint> lastHailed; // by the player, so that nobody introduces themselves twice in a row
		std::shared_ptr<spdlog::logger> log = nullptr;
		NpcCommunicator* communicator = nullptr;
	};
} // namespace Plugins::NPCControl
