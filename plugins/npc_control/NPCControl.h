#pragma once
#include <FLHook.hpp>
#include <spdlog/logger.h>
#include <spdlog/async.h>
#include <spdlog/sinks/basic_file_sink.h>

namespace Plugins::NPCControl
{
	//! An NPC that can be created
	struct Npc final : Reflectable
	{
		std::string ship = "ge_fighter";
		std::string loadout = "MP_ge_fighter";
		std::string faction = "li_n_grp";
		uint nameId = 197808;
		uint secondNameId = 197809;
		std::string pilot = "pilot_pirate_ace";
		std::string behaviour = "FIGHTER";
	};

	//! NPCs that are created together
	struct Fleet final : Reflectable
	{
		std::map<std::wstring, int> npcs = {{L"example", 5}};
	};

	//! An NPC that is created when the server starts
	struct StartupNpc final : Reflectable
	{
		std::wstring npc = L"example";
		std::string system = "li01";
		Vector position = {-33367, 120, -28810};
		Vector rotation = {0, 0, 0};
		float chance = 0;
	};

	//! Config data for this plugin
	struct Config final : Reflectable
	{
		std::string File() override { return "config/npc_control.json"; }

		std::map<std::wstring, Npc> npcs = {{L"example", Npc()}};
		std::map<std::wstring, Fleet> fleets = {{L"example", Fleet()}};
		std::vector<StartupNpc> startupNpcs = {StartupNpc()};
		std::vector<uint> randomNameIds = {197808};
	};

	//! Communicator class for this plugin. This is used by other plugins
	class NpcCommunicator : public PluginCommunicator
	{
	  public:
		inline static const char* pluginName = "NPC Control";
		explicit NpcCommunicator(const std::string& plug);

		uint PluginCall(CreateNpc, const std::wstring& name, Vector position, const Matrix& rotation, SystemId systemId, bool varyPosition);
	};

	//! Global data for this plugin
	struct Global final
	{
		std::unique_ptr<Config> config = nullptr;
		ReturnCode returnCode = ReturnCode::Default;
		std::vector<const char*> listGraphs;
		std::vector<uint> spawnedNpcs;
		std::shared_ptr<spdlog::logger> log = nullptr;
		uint dockNpc = 0;
		NpcCommunicator* communicator = nullptr;
	};
} // namespace Plugins::NPCControl
