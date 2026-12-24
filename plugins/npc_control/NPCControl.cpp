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
		const auto& names = global->config->randomNameIds;
		return names.empty() ? 0 : names[Hk::Math::RandomInt(0, names.size() - 1)];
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
	 * @brief Checks to ensure an NPC is valid before attempting to spawn it, because the game would crash otherwise. Loadout and faction are optional.
	 */
	bool CheckNpc(const std::wstring& name)
	{
		const auto found = global->config->npcs.find(name);
		if (found == global->config->npcs.end())
		{
			Console::ConErr(std::format("There is no NPC with the name '{}' in the settings.", wstos(name)));
			return false;
		}

		const auto& npc = found->second;
		bool isValid = true;
		const auto check = [&isValid, &name](bool isKnown, const char* what, const std::string& nickname) {
			if (isKnown)
				return;
			Console::ConErr(std::format("The {} '{}' of the NPC '{}' does not exist, so it can't be created.", what, nickname, wstos(name)));
			isValid = false;
		};

		EquipDescVector loadout;
		pub::GetLoadout(loadout, CreateID(npc.loadout.c_str()));
		uint faction = 0;
		pub::Reputation::GetReputationGroup(faction, npc.faction.c_str());

		check(Archetype::GetShip(CreateID(npc.ship.c_str())), "ship", npc.ship);
		check(npc.loadout.empty() || !loadout.equip.empty(), "loadout", npc.loadout);
		check(npc.faction.empty() || faction != UINT_MAX, "faction", npc.faction);
		check(Hk::Personalities::GetPersonality(npc.pilot).has_value(), "pilot", npc.pilot);
		return isValid;
	}

	/** @ingroup NPCControl
	 * @brief Function to spawn an NPC
	 */
	uint CreateNPC(const std::wstring& name, Vector position, const Matrix& rotation, SystemId systemId, bool varyPosition)
	{
		if (!CheckNpc(name))
			return 0;

		Console::ConDebug(std::format("Spawning npc '{}'", wstos(name)));
		const Npc& arch = global->config->npcs[name];

		pub::SpaceObj::ShipInfo si;
		memset(&si, 0, sizeof(si));
		si.iFlag = 1;
		si.iSystem = systemId;
		si.shipArchetype = CreateID(arch.ship.c_str());
		si.mOrientation = rotation;
		si.iLoadout = CreateID(arch.loadout.c_str());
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
		if (arch.nameId != 0)
		{
			pilot_name.append_string(arch.nameId);
			if (arch.secondNameId != 0)
			{
				pilot_name.append_string(arch.secondNameId);
			}
		}
		else
		{
			pilot_name.append_string(RandomInfocardID()); // ids that replaces %s0
			pilot_name.append_string(RandomInfocardID()); // ids that replaces %s1
		}
		pilot_name.end_mad_lib();

		pub::Reputation::Alloc(si.iRep, scanner_name, pilot_name);
		uint faction = 0;
		pub::Reputation::GetReputationGroup(faction, arch.faction.c_str());
		pub::Reputation::SetAffiliation(si.iRep, faction);

		// Get personality
		pub::AI::SetPersonalityParams personalityParams;
		personalityParams.iStateGraph = pub::StateGraph::get_state_graph(arch.behaviour.c_str(), pub::StateGraph::TYPE_STANDARD);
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

		global->config = std::make_unique<Config>(Serializer::JsonToObject<Config>());
	}

	/** @ingroup NPCControl
	 * @brief Main Load Settings function, calls the one above. Had to use this hook instead of LoadSettings otherwise NPCs wouldnt appear on server startup
	 */
	void AfterStartup()
	{
		LoadSettings();

		// Check validity of NPCs on server startup and print any problems to the console
		for (const auto& [name, npc] : global->config->npcs)
			CheckNpc(name);

		int spawned = 0;
		for (const auto& npc : global->config->startupNpcs)
		{
			if (Hk::Math::RandomFloat(0, 100) >= npc.chance)
				continue;
			if (CreateNPC(npc.npc, npc.position, EulerMatrix(npc.rotation), CreateID(npc.system.c_str()), false))
				spawned++;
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

		if (!global->config->npcs.contains(NpcType))
		{
			cmds->Fail(std::format("There is no NPC {}. npclist shows them all.", wstos(NpcType)));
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
		cmds->Ok();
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

		commands->Ok();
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

		commands->Ok();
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

		commands->Ok();
	}

	/** @ingroup NPCControl
	 * @brief Admin command to list NPCs
	 */
	void AdminCmdListNPCs(CCmds* commands)
	{
		commands->Print(std::format("Available NPCs: {}", global->config->npcs.size()));

		for (auto const& [name, npc] : global->config->npcs)
			commands->Print(std::format("|{}", wstos(name)));
	}

	/** @ingroup NPCControl
	 * @brief Admin command to list NPC fleets
	 */
	void AdminCmdListNPCFleets(CCmds* cmds)
	{
		cmds->Print(std::format("Available fleets: {}", global->config->fleets.size()));

		for (auto const& [name, npc] : global->config->fleets)
			cmds->Print(std::format("|{}", wstos(name)));
	}

	/** @ingroup NPCControl
	 * @brief Admin command to spawn a Fleet
	 */
	void AdminCmdAIFleet(CCmds* commands, const std::wstring& fleetName)
	{
		const auto fleet = global->config->fleets.find(fleetName);
		if (fleet == global->config->fleets.end())
		{
			commands->Fail(std::format("There is no fleet {}. fleetlist shows them all.", wstos(fleetName)));
			return;
		}

		for (const auto& [name, amount] : fleet->second.npcs)
			AdminCmdAIMake(commands, static_cast<uint>(std::max(amount, 1)), name);
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"aicreate", L"<count> <npc name>", AdminCmdAIMake, L"Creates NPCs next to you.")),
	    CannotBeUndone(
	        AdminCommand(RIGHT_SUPERADMIN, L"aidestroy", L"", AdminCmdAIKill, L"Destroys the NPC that you have targeted, or all that were created.")),
	    AdminCommand(
	        RIGHT_SUPERADMIN, L"aicancel", L"", AdminCmdAICancel, L"Takes back the orders of the NPC that you have targeted, or of all that were created."),
	    AdminCommand(RIGHT_SUPERADMIN, L"aifollow", L"[player]", AdminCmdAIFollow, L"Lets the NPCs that were created follow a player."),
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

REFL_AUTO(type(Npc), field(ship, AttrPick(GameList::Ships), AttrHelp("What it flies.")),
    field(loadout, AttrPick(GameList::Loadouts), AttrHelp("What is mounted on the ship. The name shows which ship the loadout is for.")),
    field(faction, AttrPick(GameList::Factions), AttrHelp("Who it belongs to.")),
    field(nameId, AttrPick(GameList::Texts),
        AttrHelp("The first part of its name. The button searches in all texts of the game. With 0, it gets a random name.")),
    field(secondNameId, AttrPick(GameList::Texts), AttrHelp("The second part of its name. With 0, there is none.")),
    field(pilot, AttrPick(GameList::Pilots), AttrHelp("How well it flies and fights.")),
    field(behaviour, AttrOptions("FIGHTER TRANSPORT GUNBOAT CRUISER NOTHING"), AttrHelp("How it moves. This should fit to the ship.")));
REFL_AUTO(type(Fleet),
    field(npcs, AttrPickFrom("npcs"), AttrColumns("NPC", "Count"), AttrHelp("Which of the NPCs from the settings are in the fleet, and how many of each.")));
REFL_AUTO(type(StartupNpc), field(npc, AttrPickFrom("npcs"), AttrHelp("One of the NPCs from the settings.")),
    field(system, AttrPick(GameList::Systems), AttrHelp("The system where it appears.")),
    field(position, AttrHelp("Where it appears in the system, in metres from the middle. y is the height.")),
    field(rotation, AttrHelp("How it is turned around x, y and z, in degrees.")),
    field(chance, AttrMin {0.0f}, AttrMax {100.0f}, AttrHelp("How likely it is to appear, in percent. With 0 it never does, and with 100 always.")));
REFL_AUTO(type(Config), field(npcs, AttrColumns("NPC"), AttrHelp("The NPCs that admins can create with .aicreate, and that fleets and other plugins use.")),
    field(fleets, AttrColumns("Fleet"), AttrHelp("Groups of NPCs that admins can create with .aifleet.")),
    field(startupNpcs, AttrHelp("The NPCs that appear when the server starts.")),
    field(randomNameIds, AttrPick(GameList::Texts), AttrHelp("The names for NPCs that have none. Two of these are chosen for each.")));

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
