#pragma once
#include <FLHook.hpp>
#include <spdlog/logger.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace Plugins::NPCControl
{
	/** @brief An NPC that can be created. */
	struct Npc final : Reflectable
	{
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

		std::map<std::wstring, Npc> npcs = {{L"example", Npc()}};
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
