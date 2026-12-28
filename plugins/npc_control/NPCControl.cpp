#include "NPCControl.h"

namespace Plugins::NPCControl
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/**
	 * @brief Picks one of the names from the settings.
	 * @return The number of the text, or 0 if there are none.
	 */
	uint RandomInfocardID()
	{
		const auto& names = global->config.randomNameIds;
		return names.empty() ? 0 : names[Hk::Math::RandomInt(0, names.size() - 1)];
	}

	/**
	 * @brief Checks whether a ship is one of our NPCs, and forgets it if so.
	 * @param ship The ship.
	 * @return True if that is the case.
	 */
	bool IsHookNPC(CShip* ship)
	{
		if (ship->is_player() || !global->spawnedNpcs.erase(ship->get_id()))
			return false;

		ship->clear_equip_and_cargo();
		return true;
	}

	/**
	 * @brief Called when a ship was destroyed.
	 * @param ecx The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed([[maybe_unused]] DamageList** _dmg, [[maybe_unused]] const DWORD** ecx, const uint& kill)
	{
		if (kill)
		{
			CShip* cShip = Hk::Player::CShipFromShipDestroyed(ecx);
			IsHookNPC(cShip);
		}
	}

	/**
	 * @brief Finds an NPC in the settings, or tells the admins that it is not there.
	 * @param name Its name in the settings.
	 * @return The NPC, or nullptr.
	 */
	static const Npc* FindNpc(const std::wstring& name)
	{
		const auto found = global->config.npcs.find(name);
		if (found != global->config.npcs.end())
			return &found->second;

		Console::ConErr(std::format("There is no NPC with the name '{}' in the settings.", wstos(name)));
		return nullptr;
	}

	/**
	 * @brief Finds out what the pilot of an NPC looks like.
	 * @param npc The NPC.
	 * @return Its head, its body and what it wears.
	 */
	static Costume CreateCostume(const Npc& npc)
	{
		Costume costume {};
		costume.head = CreateID(npc.head.c_str());
		costume.body = CreateID(npc.body.c_str());
		if (!npc.accessory.empty())
			costume.accessory[costume.accessories++] = CreateID(npc.accessory.c_str());
		return costume;
	}

	/**
	 * @brief Checks whether everything about an NPC exists in the game, because the game would crash otherwise. The loadout and the faction are optional.
	 * @param name The name of the NPC in the settings.
	 * @return True if that is the case.
	 */
	bool CheckNpc(const std::wstring& name)
	{
		const auto* found = FindNpc(name);
		if (!found)
			return false;

		const auto& npc = *found;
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

	/**
	 * @brief Creates the names and the faction of an NPC.
	 * @param arch The NPC from the settings.
	 * @return The ID of the reputation.
	 */
	static int CreateReputation(const Npc& arch)
	{
		// If this is empty, the scanner shows the name of the pilot
		FmtStr scanner_name(0, nullptr);
		scanner_name.begin_mad_lib(0);
		scanner_name.end_mad_lib();

		FmtStr pilot_name(0, nullptr);
		pilot_name.begin_mad_lib(16163); // the text "%s0 %s1"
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
			pilot_name.append_string(RandomInfocardID()); // the first name
			pilot_name.append_string(RandomInfocardID()); // the last name
		}
		pilot_name.end_mad_lib();

		int reputation = 0;
		pub::Reputation::Alloc(reputation, scanner_name, pilot_name);
		uint faction = 0;
		pub::Reputation::GetReputationGroup(faction, arch.faction.c_str());
		pub::Reputation::SetAffiliation(reputation, faction);
		return reputation;
	}

	/**
	 * @brief Creates an NPC.
	 * @param name The name of the NPC in the settings.
	 * @param position The position.
	 * @param rotation The orientation.
	 * @param systemId The system.
	 * @param varyPosition Whether it can be a bit away from the position, so that several NPCs don't collide.
	 * @return The ID of its ship, or 0 if it is not possible.
	 */
	uint CreateNPC(const std::wstring& name, Vector position, const Matrix& rotation, SystemId systemId, bool varyPosition)
	{
		if (!CheckNpc(name))
			return 0;

		Console::ConDebug(std::format("Spawning npc '{}'", wstos(name)));
		const Npc& arch = global->config.npcs[name];

		pub::SpaceObj::ShipInfo si;
		memset(&si, 0, sizeof(si));
		si.iFlag = 1;
		si.iSystem = systemId;
		si.shipArchetype = CreateID(arch.ship.c_str());
		si.mOrientation = rotation;
		si.iLoadout = CreateID(arch.loadout.c_str());
		si.costume = CreateCostume(arch);
		si.iPilotVoice = CreateID(arch.voice.c_str());
		si.iHealth = UINT_MAX; // the maximum of the ship
		si.iLevel = 19;

		si.vPos = varyPosition ? Hk::Math::RandomPlaceNear(position) : position;
		si.iRep = CreateReputation(arch);

		uint spaceObj = 0;
		pub::SpaceObj::Create(spaceObj, si);
		Hk::Personalities::SetPilot(spaceObj, arch.pilot, arch.behaviour);

		global->spawnedNpcs[spaceObj] = arch;
		if (global->log)
			global->log->log(spdlog::level::info, "Created " + wstos(name));

		return spaceObj;
	}

	/** @brief Opens the log of the NPCs. It must not be asynchronous, because the DLL can't be unloaded while a thread of it is running. */
	static void OpenLog()
	{
		try
		{
			global->log = spdlog::basic_logger_mt("npcs", "logs/npc.log");
			global->log->flush_on(spdlog::level::info);
		}
		catch (const std::exception& ex)
		{
			// An unwritable logs directory must not stop the plugin from loading.
			Console::ConWarn(std::format("NPC Control: unable to open logs/npc.log for writing ({}).", ex.what()));
		}
	}

	/** @brief Reads the settings. */
	void LoadSettings()
	{
		if (!global->log)
			OpenLog();

		global->config = Serializer::JsonToObject<Config>();
	}

	/** @brief Creates the NPCs that are there from the start. LoadSettings is too early for that, so this is called after the server has started. */
	void AfterStartup()
	{
		for (const auto& [name, npc] : global->config.npcs)
			CheckNpc(name);

		int spawned = 0;
		for (const auto& npc : global->config.startupNpcs)
		{
			if (Hk::Math::RandomFloat(0, 100) >= npc.chance)
				continue;
			if (CreateNPC(npc.npc, npc.position, EulerMatrix(npc.rotation), CreateID(npc.system.c_str()), false))
				spawned++;
		}
		Console::ConInfo(std::format("{} NPCs loaded on startup", spawned));
	}

	/**
	 * @brief Answers an order for NPCs, or tells the admin that there are none.
	 * @param admin Who has given the order.
	 * @param count For how many NPCs it was.
	 * @param before The answer up to the number of NPCs.
	 * @param after The rest of the answer.
	 */
	static void AnswerForNpcs(CCmds* admin, size_t count, const std::string& before, const std::string& after = ".")
	{
		admin->Print("OK", count ? std::format("{} {} NPC{}{}", before, count, count == 1 ? "" : "s", after) : "There are no NPCs for this.");
	}

	/**
	 * @brief Creates NPCs at the ship of an admin, and tells the admin if it does not work.
	 * @param cmds The admin.
	 * @param amount How many.
	 * @param npc The name of the NPC in the settings.
	 * @return True if it has worked.
	 */
	static bool CreateNextToAdmin(CCmds* cmds, uint amount, const std::wstring& npc)
	{
		if (!global->config.npcs.contains(npc))
		{
			cmds->Fail(std::format("There is no NPC {}. npclist shows them all.", wstos(npc)));
			return false;
		}

		const auto ship = Hk::Player::GetShip(cmds->GetAdminName());
		if (cmds->HasFailed(ship))
			return false;

		const SystemId system = Hk::Player::GetSystem(cmds->GetAdminName()).value();
		const auto [position, rotation] = Hk::Solar::GetLocation(ship.value(), IdType::Ship).value();
		for (uint i = 0; i < std::max(amount, 1u); i++)
			CreateNPC(npc, position, rotation, system, true);
		return true;
	}

	/**
	 * @brief The admin command "aicreate": creates NPCs at the ship of the admin.
	 * @param cmds Who has typed the command.
	 * @param amount How many.
	 * @param NpcType The name of the NPC in the settings.
	 */
	void AdminCmdAIMake(CCmds* cmds, uint amount, const std::wstring& NpcType)
	{
		if (CreateNextToAdmin(cmds, amount, NpcType))
			cmds->Print(std::format("Created {} x {}.", std::max(amount, 1u), wstos(NpcType)));
	}

	/**
	 * @brief Finds the NPCs that an order is for: the one that an admin targets, or all of them if the target is something else.
	 * @param characterName The name of the admin.
	 * @return The ships of the NPCs.
	 */
	std::vector<uint> GetNpcsToOrder(const std::wstring& characterName)
	{
		if (const auto target = Hk::Player::GetTarget(characterName); target.has_value() && global->spawnedNpcs.contains(target.value()))
			return {target.value()};

		const auto ships = std::views::keys(global->spawnedNpcs);
		return {ships.begin(), ships.end()};
	}

	/**
	 * @brief Finds the NPCs that an order is for, if they have to fly to a ship. Those in other systems can't get there.
	 * @param characterName The name of the admin.
	 * @param ship The ship.
	 * @return The ships of the NPCs.
	 */
	static std::vector<uint> GetNpcsToSend(const std::wstring& characterName, uint ship)
	{
		const auto getSystem = [](uint object) {
			uint system = 0;
			pub::SpaceObj::GetSystem(object, system);
			return system;
		};
		auto npcs = GetNpcsToOrder(characterName);
		std::erase_if(npcs, [&](uint npc) { return getSystem(npc) != getSystem(ship); });
		return npcs;
	}

	/**
	 * @brief The admin command "aidestroy": destroys the targeted NPC, or all that were created.
	 * @param commands Who has typed the command.
	 */
	void AdminCmdAIKill(CCmds* commands)
	{
		const auto npcs = GetNpcsToOrder(commands->GetAdminName()); // a copy, because the ShipDestroy hook modifies the list
		for (const auto& npc : npcs)
			pub::SpaceObj::Destroy(npc, DestroyType::FUSE);

		AnswerForNpcs(commands, npcs.size(), "Destroyed");
	}

	/**
	 * @brief The admin command "aicome": lets the NPCs come to the ship of the admin.
	 * @param commands Who has typed the command.
	 */
	void AdminCmdAICome(CCmds* commands)
	{
		const auto ship = Hk::Player::GetShip(commands->GetAdminName());
		if (commands->HasFailed(ship))
			return;

		auto [pos, rot] = Hk::Solar::GetLocation(ship.value(), IdType::Ship).value();

		const auto npcs = GetNpcsToSend(commands->GetAdminName(), ship.value());
		for (const auto& npc : npcs)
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

		AnswerForNpcs(commands, npcs.size(), "Ordered", " to come to you.");
	}

	/**
	 * @brief Lets an NPC follow a ship.
	 * @param ship The ship.
	 * @param npc The ship of the NPC.
	 */
	void AiFollow(uint ship, uint npc)
	{
		pub::AI::DirectiveCancelOp cancelOP;
		pub::AI::SubmitDirective(npc, &cancelOP);
		pub::AI::DirectiveFollowOp testOP;
		testOP.iFollowSpaceObj = ship;
		testOP.fMaxDistance = 100;
		pub::AI::SubmitDirective(npc, &testOP);
	}

	/**
	 * @brief The admin command "aifollow": lets the NPCs follow a player.
	 * @param commands Who has typed the command.
	 * @param player The player that the NPCs follow. Without one, it is the admin.
	 */
	void AdminCmdAIFollow(CCmds* commands, const std::optional<CharacterName>& player)
	{
		const std::wstring characterName = player.value_or(CharacterName {commands->GetAdminName()});
		const auto ship = Hk::Player::GetShip(characterName);
		if (commands->HasFailed(ship))
			return;

		const auto npcs = GetNpcsToSend(commands->GetAdminName(), ship.value());
		for (const auto& npc : npcs)
			AiFollow(ship.value(), npc);

		AnswerForNpcs(commands, npcs.size(), "Ordered", std::format(" to follow {}.", wstos(characterName)));
	}

	/**
	 * @brief The admin command "aicancel": lets the NPCs forget their orders.
	 * @param commands Who has typed the command.
	 */
	void AdminCmdAICancel(CCmds* commands)
	{
		const auto npcs = GetNpcsToOrder(commands->GetAdminName());
		for (const auto& npc : npcs)
		{
			pub::AI::DirectiveCancelOp cancelOp;
			pub::AI::SubmitDirective(npc, &cancelOp);
		}

		AnswerForNpcs(commands, npcs.size(), "Cancelled the orders of");
	}

	/**
	 * @brief The admin command "npclist": lists the NPCs that can be created.
	 * @param commands Who has typed the command.
	 */
	void AdminCmdListNPCs(CCmds* commands)
	{
		commands->Print(std::format("Available NPCs: {}", global->config.npcs.size()));

		for (auto const& [name, npc] : global->config.npcs)
			commands->Print(std::format("|{}", wstos(name)));
	}

	/**
	 * @brief The admin command "fleetlist": lists the fleets that can be created.
	 * @param cmds Who has typed the command.
	 */
	void AdminCmdListNPCFleets(CCmds* cmds)
	{
		cmds->Print(std::format("Available fleets: {}", global->config.fleets.size()));

		for (auto const& [name, npc] : global->config.fleets)
			cmds->Print(std::format("|{}", wstos(name)));
	}

	/**
	 * @brief The admin command "aifleet": creates all NPCs of a fleet.
	 * @param commands Who has typed the command.
	 * @param fleetName The name of the fleet in the settings.
	 */
	void AdminCmdAIFleet(CCmds* commands, const std::wstring& fleetName)
	{
		const auto fleet = global->config.fleets.find(fleetName);
		if (fleet == global->config.fleets.end())
		{
			commands->Fail(std::format("There is no fleet {}. fleetlist shows them all.", wstos(fleetName)));
			return;
		}

		for (const auto& [name, amount] : fleet->second.npcs)
		{
			if (!CreateNextToAdmin(commands, static_cast<uint>(std::max(amount, 1)), name))
				return;
		}
		commands->Print(std::format("Created the fleet {}.", wstos(fleetName)));
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Answers on the radio
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Chooses one of several voice lines.
	 * @param lines The nicknames of the lines.
	 * @return One of them.
	 */
	static std::string ChooseLine(const std::vector<std::string>& lines)
	{
		return lines[Hk::Math::RandomInt(0, lines.size() - 1)];
	}

	/**
	 * @brief Checks whether an NPC is an enemy of a player.
	 * @param npc The ship of the NPC.
	 * @param client The player.
	 * @return True if that is the case.
	 */
	static bool IsEnemy(uint npc, ClientId client)
	{
		constexpr float HOSTILE = -0.6f;
		int npcReputation = 0;
		int playerReputation = 0;
		float attitude = 0;
		pub::SpaceObj::GetRep(npc, npcReputation);
		pub::Player::GetRep(client, playerReputation);
		pub::Reputation::GetAttitude(npcReputation, playerReputation, attitude);
		return attitude <= HOSTILE;
	}

	/**
	 * @brief Lets a pilot say who it is, for example "This is Liberty Navy Alpha 3-4". The same ship always has the same number.
	 * @param ship The ship of the NPC.
	 * @param faction Who it belongs to.
	 * @return The voice lines.
	 */
	static std::vector<std::string> Introduce(uint ship, const std::string& faction)
	{
		constexpr uint FORMATIONS = 29;
		constexpr uint NUMBERS = 9;
		return {
		    "gcs_misc_thisis+",
		    std::format("gcs_refer_faction_{}_short", faction.substr(0, faction.rfind("_grp"))),
		    std::format("gcs_refer_formationdesig_{:02}", ship % FORMATIONS + 1),
		    std::format("gcs_misc_number_{}", ship / FORMATIONS % NUMBERS + 1),
		    "gcs_misc_dash",
		    std::format("gcs_misc_number_{}-", ship % NUMBERS + 1),
		};
	}

	/**
	 * @brief Lets a pilot say how badly its ship is damaged.
	 * @param ship The ship of the NPC.
	 * @return The voice line.
	 */
	static std::string DescribeDamage(uint ship)
	{
		float hull = 0;
		pub::SpaceObj::GetRelativeHealth(ship, hull);
		return std::format("gcs_fidget_saystatus_damage{}_01-", hull > 0.95f ? "none" : hull > 0.6f ? "small" : hull > 0.3f ? "medium" : "large");
	}

	/**
	 * @brief Decides what an NPC answers to a player.
	 * @param ship The ship of the NPC.
	 * @param npc Its settings.
	 * @param client The player.
	 * @return The voice lines. There are none if it has nothing to say.
	 */
	static std::vector<std::string> CreateAnswer(uint ship, const Npc& npc, ClientId client)
	{
		if (!npc.hailLines.empty())
			return {ChooseLine(npc.hailLines)};

		const std::string voice = ToLower(npc.voice);
		if (!voice.starts_with("pilot_"))
			return {};

		const bool isFighter = voice.starts_with("pilot_f_"); // the others can hardly say more than who they are
		if (isFighter && IsEnemy(ship, client))
			return {ChooseLine({"gcs_dhail_angry_response_01-", "gcs_phail_combatblowoff_01-"})};

		if (std::exchange(global->lastHailed[client], ship) == ship)
			return {ChooseLine(isFighter ? std::vector<std::string> {"gcs_phail_blowoff_01-", "gcs_phail_blowoff_02-"}
			                             : std::vector<std::string> {"gcs_misc_ack_01-", "gcs_misc_ack_02-", "gcs_misc_ack_03-"})};

		auto answer = Introduce(ship, ToLower(npc.faction));
		if (isFighter)
			answer.push_back(DescribeDamage(ship));
		return answer;
	}

	/**
	 * @brief Called before a player hails somebody. The game only knows the NPCs that it has created itself, so it can't let ours answer.
	 * @param playerShip The ship of the player.
	 * @param target Who is hailed.
	 * @param client The player.
	 */
	void Hail(const uint& playerShip, const uint& target, ClientId& client)
	{
		const auto npc = global->spawnedNpcs.find(target);
		if (npc == global->spawnedNpcs.end())
			return;

		global->returnCode = ReturnCode::SkipFunctionCall;
		auto lines = CreateIDs(CreateAnswer(target, npc->second, client));
		if (!lines.empty()) // the game takes the voice, the look and the name from the ship
			pub::SpaceObj::SendComm(target, playerShip, 0, nullptr, 0, lines.data(), static_cast<int>(lines.size()), 0, 0.5f, true);
	}

	/**
	 * @brief Lets an NPC say something on the radio. Its ship doesn't have to be there, so it can also be somebody at a base, or whose ship was destroyed.
	 * @param name The name of the NPC in the settings.
	 * @param line The nickname of what it says.
	 * @param client The player who hears it.
	 */
	void SayToPlayer(const std::wstring& name, const std::string& line, ClientId client)
	{
		const auto* npc = FindNpc(name);
		const auto ship = Hk::Player::GetShip(client);
		if (!npc || ship.has_error())
			return;

		const Costume costume = CreateCostume(*npc);
		const uint pilotName = npc->nameId ? npc->nameId : RandomInfocardID();
		uint lineId = CreateID(line.c_str());
		pub::SpaceObj::SendComm(0, ship.value(), CreateID(npc->voice.c_str()), &costume, pilotName, &lineId, 1, 0, 0.5f, false);
	}

	/**
	 * @brief Forgets a player who leaves.
	 * @param client The player.
	 */
	void ClearClientInfo(ClientId& client)
	{
		global->lastHailed.erase(client);
	}

	const std::vector adminCommands = {
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"aicreate", L"<count> <npc name>", AdminCmdAIMake, L"Creates NPCs next to you.")),
	    CannotBeUndone(
	        AdminCommand(RIGHT_SUPERADMIN, L"aidestroy", L"", AdminCmdAIKill, L"Destroys the NPC that you have targeted, or all that were created.")),
	    AdminCommand(
	        RIGHT_SUPERADMIN, L"aicancel", L"", AdminCmdAICancel, L"Takes back the orders of the NPC that you have targeted, or of all that were created."),
	    AdminCommand(RIGHT_SUPERADMIN, L"aifollow", L"[player]", AdminCmdAIFollow,
	        L"Lets the NPC that you have targeted, or all that were created, follow you or another player in the same system."),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"aicome", L"", AdminCmdAICome,
	        L"Calls the NPC that you have targeted, or all that were created, to you. They have to be in the same system.")),
	    OnlyInGame(AdminCommand(RIGHT_SUPERADMIN, L"aifleet", L"<fleet name>", AdminCmdAIFleet, L"Creates a fleet of NPCs next to you.")),
	    AdminCommand(RIGHT_SUPERADMIN, L"fleetlist", L"", AdminCmdListNPCFleets, L"Lists the fleets that can be created."),
	    AdminCommand(RIGHT_SUPERADMIN, L"npclist", L"", AdminCmdListNPCs, L"Lists the NPCs that can be created."),
	};

	NpcCommunicator::NpcCommunicator(const std::string& plug) : PluginCommunicator(plug)
	{
		this->CreateNpc = CreateNPC;
		this->Say = SayToPlayer;
	}
} // namespace Plugins::NPCControl

using namespace Plugins::NPCControl;

DefaultDllMainSettings(LoadSettings);

REFL_AUTO(type(Npc), field(ship, AttrPick(GameList::Ships), AttrHelp("What it flies.")),
    field(loadout, AttrPick(GameList::Loadouts), AttrHelp("What is mounted on the ship. The name shows which ship the loadout is for.")),
    field(faction, AttrPick(GameList::Factions), AttrHelp("Who it belongs to.")),
    field(nameId, AttrPick(GameList::Texts),
        AttrHelp("The first part of its name. The button searches in all texts of the game. With 0, it gets a random name.")),
    field(secondNameId, AttrPick(GameList::Texts), AttrHelp("The second part of its name. With 0, there is none.")),
    field(pilot, AttrPick(GameList::Pilots), AttrHelp("How well it flies and fights.")),
    field(behaviour, AttrOptions("FIGHTER TRANSPORT GUNBOAT CRUISER NOTHING"), AttrHelp("How it moves. This should fit to the ship.")),
    field(voice,
        AttrHelp("The nickname of the voice of its pilot. The page \"Voice Lines\" of the guide lists all of them. If this is empty, it never says anything.")),
    field(head, AttrPick(GameList::BodyParts), AttrHelp("The head of its pilot.")),
    field(body, AttrPick(GameList::BodyParts), AttrHelp("The body of its pilot.")),
    field(accessory, AttrPick(GameList::BodyParts), AttrHelp("What its pilot wears, for example a headset. If this is empty, it is nothing.")),
    field(hailLines,
        AttrHelp("What its pilot answers when a player hails it: the nicknames of lines that this voice has. One of them is chosen each time. If there are "
                 "none, voices that start with pilot_ answer like the NPCs of the game, and all others stay silent.")));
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

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param pi What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* pi)
{
	pi->name(NpcCommunicator::pluginName);
	pi->shortName("npc_control");
	pi->description("Admins can create ships of NPCs and tell them what to do, for example for events.");
	pi->settings<Config>();
	pi->adminCommands(&adminCommands);
	pi->returnCode(&global->returnCode);
	pi->emplaceHook(HookedCall::FLHook__LoadSettings, &LoadSettings, HookStep::After);
	pi->emplaceHook(HookedCall::IServerImpl__Startup, &AfterStartup, HookStep::After);
	pi->emplaceHook(HookedCall::IEngine__ShipDestroyed, &ShipDestroyed);
	pi->emplaceHook(HookedCall::IServerImpl__Hail, &Hail);
	pi->emplaceHook(HookedCall::FLHook__ClearClientInfo, &ClearClientInfo, HookStep::After);

	global->communicator = new NpcCommunicator(NpcCommunicator::pluginName);
	PluginCommunicator::ExportPluginCommunicator(global->communicator);
}
