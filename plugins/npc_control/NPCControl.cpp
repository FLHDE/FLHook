/**
 * @date Dec, 2015
 * @author Discovery Devs, Raikkonen
 * @defgroup NPCControl NPC Control
 * @brief
 * The NPC Control plugin allows admins to spawn and control NPC ships using any ship loadout in the server files.
 * This is especially useful during events.
 *
 * @paragraph cmds Player Commands
 * None
 *
 * @paragraph adminCmds Admin Commands
 * All commands are prefixed with '.' unless explicitly specified.
 * - aicreate <number> <name> - Creates X amount of the specified NPCs. The name for the NPC is configured in the json file.
 * - aidestroy - Destroys the targeted ship if it was spawned using this plugin. Otherwise, destroy all spawned ships.
 * - aicancel - Cancels the current command given to the targeted ship, or to all spawned ships.
 * - aifollow [player] - Instructs the ship that this player targets, or else all spawned ships, to follow the player. Without a name, they follow you.
 * - aicome - Make the spawned ships fly to your position.
 * - aifleet <name> - Spawn a fleet of ships specified in the config file.
 * - fleetlist - List available fleets to spawn.
 * - npclist - List available singular NPCs.
 *
 * @paragraph configuration Configuration
 * @code
 * {
 *     "fleetInfo": {
 *         "example": {
 *             "member": {
 *                 "example": 5
 *             },
 *             "name": "example"
 *         }
 *     },
 *     "npcInfo": {
 *         "example": {
 *             "graph": "FIGHTER",
 *             "iff": "fc_fl_grp",
 *             "infocard2Id": 197809,
 *             "infocardId": 197808,
 *             "loadout": "MP_ge_fighter",
 *             "pilot": "pilot_pirate_ace",
 *             "shipArch": "ge_fighter"
 *         }
 *     },
 *     "npcInfocardIds": [
 *         197808
 *     ],
 *     "startupNpcs": [
 *         {
 *             "name": "example",
 *             "position": [
 *                 -33367.0,
 *                 120.0,
 *                 -28810.0
 *             ],
 *             "spawnChance": 1.0,
 *             "rotation": [
 *                 0.0,
 *                 0.0,
 *                 0.0
 *             ],
 *             "system": "li01"
 *         }
 *     ]
 * }
 * @endcode
 *
 * @paragraph ipc IPC Interfaces Exposed
 * NpcCommunicator: exposes CreateNpc method with parameters (const std::wstring& name, Vector position, const Matrix& rotation, SystemId systemId, bool
 * varyPosition)
 */

#include "NPCControl.h"

namespace Plugins::NPCControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @ingroup NPCControl
	 * @brief Return random infocard Id from list that was loaded in
	 */
	uint RandomInfocardID()
	{
		const auto& infocards = global->config->npcInfocardIds;
		return infocards.at(Hk::Math::RandomInt(0, infocards.size() - 1));
	}

	/** @ingroup NPCControl
	 * @brief Checks if a ship is one of our spawned NPCs and if so, removes it from our data
	 */
	bool IsHookNPC(CShip* ship)
	{
		// If it's a player do nothing
		if (ship->is_player())
		{
			return false;
		}

		// Is it a FLHook NPC?
		auto iter = global->spawnedNpcs.begin();
		while (iter != global->spawnedNpcs.end())
		{
			if (*iter == ship->get_id())
			{
				ship->clear_equip_and_cargo();
				global->spawnedNpcs.erase(iter);
				return true;
			}
			iter++;
		}
		return false;
	}

	/** @ingroup NPCControl
	 * @brief Hook on ship destroyed to remove from our data
	 */
	void ShipDestroyed([[maybe_unused]] DamageList** _dmg, [[maybe_unused]] const DWORD** ecx, const uint& kill)
	{
		if (kill)
		{
			CShip* cShip = Hk::Player::CShipFromShipDestroyed(ecx);
			IsHookNPC(cShip);
		}
	}

	/** @ingroup NPCControl
	 * @brief Checks to ensure an NPC is valid before attempting to spawn it. loadout, iff and pilot are all optional, but do require valid values to
	 * avoid a crash if populated
	 */
	bool CheckNpc(const std::wstring& npcName)
	{
		auto npc = global->config->npcInfo.find(npcName);
		if (npc == global->config->npcInfo.end())
		{
			Console::ConErr(std::format("The provided NPC name, '{}' was not found.", wstos(npcName)));
			return false;
		}

		bool validity = true;

		// Check solar solarArch is valid
		if (!Archetype::GetShip(CreateID(npc->second.shipArch.c_str())))
		{
			Console::ConErr(std::format("The shipArch '{}' for '{}' is invalid. Spawning this NPC may cause a crash", npc->second.shipArch, wstos(npcName)));
			validity = false;
		}

		// Check the loadout is valid
		EquipDescVector loadout;
		pub::GetLoadout(loadout, npc->second.loadoutId);

		if (!npc->second.loadout.empty() && loadout.equip.empty())
		{
			Console::ConErr(
			    std::format("The loadout '{}' loaded for '{}' is invalid. Spawning this NPC may cause a crash", npc->second.loadout, wstos(npcName)));
			validity = false;
		}

		// Check if solar iff is valid
		uint npcIff = 0;
		pub::Reputation::GetReputationGroup(npcIff, npc->second.iff.c_str());
		if (!npc->second.iff.empty() && npcIff == UINT_MAX)
		{
			Console::ConErr(
			    std::format("The reputation '{}' loaded for '{}' is invalid. Spawning this NPC may cause a crash", npc->second.iff, wstos(npcName)));
			validity = false;
		}

		// Check solar pilot is valid
		if (!npc->second.pilot.empty() && !Hk::Personalities::GetPersonality(npc->second.pilot).has_value())
		{
			Console::ConErr(std::format("The pilot '{}' loaded for '{}' is invalid. Spawning this NPC may cause a crash", npc->second.pilot, wstos(npcName)));
			validity = false;
		}
		return validity;
	}

	/** @ingroup NPCControl
	 * @brief Function to spawn an NPC
	 */
	uint CreateNPC(const std::wstring& name, Vector position, const Matrix& rotation, SystemId systemId, bool varyPosition)
	{
		if (!CheckNpc(name))
		{
			Console::ConWarn(std::format("Unable to spawn '{}', invalid data was found in the npcInfo", wstos(name)));
			return 0;
		}

		Console::ConDebug(std::format("Spawning npc '{}'", wstos(name)));
		Npc arch = global->config->npcInfo[name];

		pub::SpaceObj::ShipInfo si;
		memset(&si, 0, sizeof(si));
		si.iFlag = 1;
		si.iSystem = systemId;
		si.shipArchetype = arch.shipArchId;
		si.mOrientation = rotation;
		si.iLoadout = arch.loadoutId;
		si.iLook1 = CreateID("li_newscaster_head_gen_hat");
		si.iLook2 = CreateID("pl_female1_journeyman_body");
		si.iComm = CreateID("comm_br_darcy_female");
		si.iPilotVoice = CreateID("pilot_f_leg_f01a");
		si.iHealth = UINT_MAX; // the maximum of the ship
		si.iLevel = 19;

		if (varyPosition)
		{
			si.vPos.x = position.x + Hk::Math::RandomFloat(0, 1000);
			si.vPos.y = position.y + Hk::Math::RandomFloat(0, 1000);
			si.vPos.z = position.z + Hk::Math::RandomFloat(0, 2000);
		}
		else
		{
			si.vPos.x = position.x;
			si.vPos.y = position.y;
			si.vPos.z = position.z;
		}

		// Define the string used for the scanner name. Because the
		// following entry is empty, the pilot_name is used. This
		// can be overriden to display the ship type instead.
		FmtStr scanner_name(0, nullptr);
		scanner_name.begin_mad_lib(0);
		scanner_name.end_mad_lib();

		// Define the string used for the pilot name. The example
		// below shows the use of multiple part names.
		FmtStr pilot_name(0, nullptr);
		pilot_name.begin_mad_lib(16163); // ids of "%s0 %s1"
		if (arch.infocardId != 0)
		{
			pilot_name.append_string(arch.infocardId);
			if (arch.infocard2Id != 0)
			{
				pilot_name.append_string(arch.infocard2Id);
			}
		}
		else
		{
			pilot_name.append_string(RandomInfocardID()); // ids that replaces %s0
			pilot_name.append_string(RandomInfocardID()); // ids that replaces %s1
		}
		pilot_name.end_mad_lib();

		pub::Reputation::Alloc(si.iRep, scanner_name, pilot_name);
		pub::Reputation::SetAffiliation(si.iRep, arch.iffId);

		// Get personality
		pub::AI::SetPersonalityParams personalityParams;
		personalityParams.iStateGraph = pub::StateGraph::get_state_graph(arch.graph.c_str(), pub::StateGraph::TYPE_STANDARD);
		personalityParams.bStateId = true;
		const auto personality = Hk::Personalities::GetPersonality(arch.pilot);

		if (personality.has_error())
		{
			std::string errorMessage = arch.pilot + " is not recognised as a pilot name.";
			AddLog(LogType::Normal, LogLevel::Err, errorMessage);
			return 0;
		}

		personalityParams.personality = personality.value();

		// Create the ship in space
		uint spaceObj = 0;
		pub::SpaceObj::Create(spaceObj, si);

		// Add the personality to the space obj
		pub::AI::SubmitState(spaceObj, &personalityParams);

		global->spawnedNpcs.push_back(spaceObj);

		constexpr auto level = static_cast<spdlog::level::level_enum>(LogLevel::Info);
		std::string logMessage = "Created " + wstos(name);
		if (global->log)
		{
			global->log->log(level, logMessage);
		}

		return spaceObj;
	}

	/** @ingroup NPCControl
	 * @brief Load plugin settings into memory
	 */
	void LoadSettings()
	{
		try
		{
			global->log = spdlog::basic_logger_mt<spdlog::async_factory>("npcs", "logs/npc.log");
		}
		catch (const std::exception& ex)
		{
			// An unwritable logs directory must not stop the plugin from loading.
			global->log = nullptr;
			Console::ConWarn(std::format("NPC Control: unable to open logs/npc.log for writing ({}).", ex.what()));
		}

		auto config = Serializer::JsonToObject<Config>();

		for (auto& [name, npc] : config.npcInfo)
		{
			npc.shipArchId = CreateID(npc.shipArch.c_str());
			npc.loadoutId = CreateID(npc.loadout.c_str());
			pub::Reputation::GetReputationGroup(npc.iffId, npc.iff.c_str());
		}

		for (auto& npc : config.startupNpcs)
		{
			// Check if defined startupNpcs are valid before spawning them
			if (!config.npcInfo.contains(npc.name))
			{
				Console::ConErr(std::format("Attempted to load an NPC that was not defined in npcInfo: {}", wstos(npc.name)));
				continue;
			}

			npc.systemId = CreateID(npc.system.c_str());

			npc.positionVector.x = npc.position[0];
			npc.positionVector.y = npc.position[1];
			npc.positionVector.z = npc.position[2];

			npc.rotationMatrix = EulerMatrix({npc.rotation[0], npc.rotation[1], npc.rotation[2]});
		}

		global->config = std::make_unique<Config>(config);
	}

	/** @ingroup NPCControl
	 * @brief Main Load Settings function, calls the one above. Had to use this hook instead of LoadSettings otherwise NPCs wouldnt appear on server startup
	 */
	void AfterStartup()
	{
		LoadSettings();

		// Check validity of NPCs on server startup and print any problems to the console
		for (const auto& [key, value] : global->config->npcInfo)
		{
			CheckNpc(key);
		}

		int spawned = 0;

		// Some checks on load, to ensure that values provided for NPCs are valid. Unfortunately we can't easily check loadouts or the state graph here
		for (const auto& [key, value] : global->config->npcInfo)
		{
			// Check if NPC iff is valid
			uint npcIff = 0;
			pub::Reputation::GetReputationGroup(npcIff, value.iff.c_str());
			if (npcIff == UINT_MAX)
			{
				Console::ConErr(std::format("Loaded invalid reputation {}", value.iff));
			}

			// Check NPC pilot is valid
			if (!Hk::Personalities::GetPersonality(value.pilot).has_value())
			{
				Console::ConErr(std::format("Loaded invalid pilot {}", value.pilot));
			}

			// Check NPC shipArch is valid
			if (!Archetype::GetShip(CreateID(value.shipArch.c_str())))
			{
				Console::ConErr(std::format("Attempted to load invalid shipArch {}", value.shipArch));
			}
		}

		for (const auto& npc : global->config->startupNpcs)
		{
			// Check spawn chance is valid
			if (npc.spawnChance < 0 || npc.spawnChance > 1)
			{
				Console::ConErr(std::format("Spawn chance must be between 0 and 1 for NPC '{}'", wstos(npc.name)));
				continue;
			}

			// Spawn NPC if spawn chance allows it
			if (Hk::Math::RandomFloat(0, 1) <= npc.spawnChance)
			{
				CreateNPC(npc.name, npc.positionVector, npc.rotationMatrix, npc.systemId, false);
				spawned++;
			}
		}
		Console::ConInfo(std::format("{} NPCs loaded on startup", spawned));
	}

	/** @ingroup NPCControl
	 * @brief Admin command to make NPCs
	 */
	void AdminCmdAIMake(CCmds* cmds, uint amount, const std::wstring& NpcType)
	{
		if (!amount)
			amount = 1;

		if (const auto& iter = global->config->npcInfo.find(NpcType); iter == global->config->npcInfo.end())
		{
			cmds->Print("ERR Wrong NPC name");
			return;
		}

		const auto ship = Hk::Player::GetShip(cmds->GetAdminName());
		if (ship.has_error())
		{
			cmds->PrintError(ship.error());
			return;
		}

		SystemId system = Hk::Player::GetSystem(cmds->GetAdminName()).value();

		auto [position, rotation] = Hk::Solar::GetLocation(ship.value(), IdType::Ship).value();

		// Creation counter
		for (uint i = 0; i < amount; i++)
		{
			CreateNPC(NpcType, position, rotation, system, true);
		}
	}

	/** @ingroup NPCControl
	 * @brief The NPCs that an order is for: the one that this player targets, or all of them if the target is something else.
	 */
	std::vector<uint> GetNpcsToOrder(const std::wstring& characterName)
	{
		if (const auto target = Hk::Player::GetTarget(characterName);
		    target.has_value() && std::ranges::find(global->spawnedNpcs, target.value()) != global->spawnedNpcs.end())
			return {target.value()};

		return global->spawnedNpcs;
	}

	/** @ingroup NPCControl
	 * @brief Admin command to destroy the AI
	 */
	void AdminCmdAIKill(CCmds* commands)
	{
		// GetNpcsToOrder returns a copy, because the ShipDestroy hook modifies the list.
		for (const auto& npc : GetNpcsToOrder(commands->GetAdminName()))
			pub::SpaceObj::Destroy(npc, DestroyType::FUSE);

		commands->Print("OK");
	}

	/** @ingroup NPCControl
	 * @brief Admin command to make AI come to your position
	 */
	void AdminCmdAICome(CCmds* commands)
	{
		const auto ship = Hk::Player::GetShip(commands->GetAdminName());
		if (ship.has_error())
		{
			commands->PrintError(ship.error());
			return;
		}

		auto [pos, rot] = Hk::Solar::GetLocation(ship.value(), IdType::Ship).value();

		for (const auto& npc : global->spawnedNpcs)
		{
			pub::AI::DirectiveCancelOp cancelOP;
			pub::AI::SubmitDirective(npc, &cancelOP);

			pub::AI::DirectiveGotoOp go;
			go.iGotoType = 1;
			go.vPos = pos;
			go.vPos.x = pos.x + Hk::Math::RandomFloat(0, 500);
			go.vPos.y = pos.y + Hk::Math::RandomFloat(0, 500);
			go.vPos.z = pos.z + Hk::Math::RandomFloat(0, 500);
			go.fRange = 0;
			pub::AI::SubmitDirective(npc, &go);
		}

		commands->Print("OK");
	}

	void AiFollow(uint ship, uint npc)
	{
		pub::AI::DirectiveCancelOp cancelOP;
		pub::AI::SubmitDirective(npc, &cancelOP);
		pub::AI::DirectiveFollowOp testOP;
		testOP.iFollowSpaceObj = ship;
		testOP.fMaxDistance = 100;
		pub::AI::SubmitDirective(npc, &testOP);
	}

	/** @ingroup NPCControl
	 * @brief Admin command to make AI follow target (or admin) until death
	 */
	void AdminCmdAIFollow(CCmds* commands, const std::optional<CharacterName>& player)
	{
		// If no player specified follow the admin
		const std::wstring characterName = player.value_or(CharacterName {commands->GetAdminName()});
		const auto ship = Hk::Player::GetShip(characterName);
		if (ship.has_error())
		{
			commands->PrintError(ship.error());
			return;
		}

		for (const auto& npc : GetNpcsToOrder(characterName))
			AiFollow(ship.value(), npc);

		commands->Print(std::format("Following {}", wstos(characterName)));
	}

	/** @ingroup NPCControl
	 * @brief Admin command to cancel the current operation
	 */
	void AdminCmdAICancel(CCmds* commands)
	{
		for (const auto& npc : GetNpcsToOrder(commands->GetAdminName()))
		{
			pub::AI::DirectiveCancelOp cancelOp;
			pub::AI::SubmitDirective(npc, &cancelOp);
		}

		commands->Print("OK");
	}

	/** @ingroup NPCControl
	 * @brief Admin command to list NPCs
	 */
	void AdminCmdListNPCs(CCmds* commands)
	{
		commands->Print(std::format("Available NPCs: {}", global->config->npcInfo.size()));

		for (auto const& [name, npc] : global->config->npcInfo)
			commands->Print(std::format("|{}", wstos(name)));
	}

	/** @ingroup NPCControl
	 * @brief Admin command to list NPC fleets
	 */
	void AdminCmdListNPCFleets(CCmds* cmds)
	{
		cmds->Print(std::format("Available fleets: {}", global->config->fleetInfo.size()));

		for (auto const& [name, npc] : global->config->fleetInfo)
			cmds->Print(std::format("|{}", wstos(name)));
	}

	/** @ingroup NPCControl
	 * @brief Admin command to spawn a Fleet
	 */
	void AdminCmdAIFleet(CCmds* commands, const std::wstring& fleetName)
	{
		if (const auto& iter = global->config->fleetInfo.find(fleetName); iter != global->config->fleetInfo.end())
			for (auto const& [name, amount] : iter->second.member)
				AdminCmdAIMake(commands, static_cast<uint>(std::max(amount, 1)), name);
		else
		{
			commands->Print("ERR Wrong Fleet name");
			return;
		}
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"aicreate", L"<count> <npc name>", AdminCmdAIMake, L"Creates NPCs next to you.")),
	    WithConfirmation(
	        AdminCommand(RIGHT_SUPERADMIN, L"aidestroy", L"", AdminCmdAIKill, L"Destroys the NPC that you have targeted, or all that were created.")),
	    AdminCommand(
	        RIGHT_SUPERADMIN, L"aicancel", L"", AdminCmdAICancel, L"Takes back the orders of the NPC that you have targeted, or of all that were created."),
	    AdminCommand(RIGHT_SUPERADMIN, L"aifollow", L"[charname]", AdminCmdAIFollow, L"Lets the NPCs that were created follow a player."),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"aicome", L"", AdminCmdAICome, L"Calls the NPCs that were created to you.")),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"aifleet", L"<fleet name>", AdminCmdAIFleet, L"Creates a fleet of NPCs next to you.")),
	    AdminCommand(RIGHT_SUPERADMIN, L"fleetlist", L"", AdminCmdListNPCFleets, L"Lists the fleets that can be created."),
	    AdminCommand(RIGHT_SUPERADMIN, L"npclist", L"", AdminCmdListNPCs, L"Lists the NPCs that can be created."),
	};

	NpcCommunicator::NpcCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->CreateNpc = CreateNPC;
	}
} // namespace Plugins::NPCControl

using namespace Plugins::NPCControl;

DefaultDllMainSettings(AfterStartup);

REFL_AUTO(type(Npc), field(shipArch, AttrPick(GameList::Ships), AttrHelp("The ship.")),
    field(loadout, AttrPick(GameList::Loadouts), AttrHelp("What is mounted on the ship.")), field(iff, AttrPick(GameList::Factions), AttrHelp("The faction.")),
    field(infocardId, AttrHelp("The number of the text for the name. With 0, a random name is used.")),
    field(infocard2Id, AttrHelp("The number of the text for the second part of the name.")),
    field(pilot, AttrPick(GameList::Pilots), AttrHelp("How well the NPC flies and fights.")),
    field(graph, AttrHelp("How the ship moves: FIGHTER, TRANSPORT, GUNBOAT, CRUISER or NOTHING.")));
REFL_AUTO(type(Fleet), field(name, AttrHelp("The name of the fleet.")), field(member, AttrHelp("The NPCs in the fleet, and how many of each.")));
REFL_AUTO(type(StartupNpc), field(name, AttrHelp("The name of the NPC in the list of NPCs.")),
    field(system, AttrPick(GameList::Systems), AttrHelp("The system where it appears.")),
    field(position, AttrHelp("Where it appears in the system: x, y and z, one in each line.")),
    field(rotation, AttrHelp("How it is turned around x, y and z in degrees, one in each line.")),
    field(spawnChance, AttrHelp("How likely it is to appear, from 0 (never) to 1 (always).")));
REFL_AUTO(type(Config), field(npcInfo, AttrHelp("The NPCs that admins and other plugins can create.")),
    field(fleetInfo, AttrHelp("Groups of NPCs that are created together.")), field(startupNpcs, AttrHelp("The NPCs that appear when the server starts.")),
    field(npcInfocardIds, AttrHelp("The numbers of the texts for random names.")));

extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name(NpcCommunicator::pluginName);
	pi->shortName("npc_control");
	pi->mayUnload(true);
	pi->settings<Config>();
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->versionMajor(PluginMajorVersion::VERSION_04);
	pi->versionMinor(PluginMinorVersion::VERSION_00);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &AfterStartup, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);

	// Register IPC
	global->communicator = new NpcCommunicator(NpcCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator);
}
