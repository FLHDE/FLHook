#include "Missions.hpp"

IMPORT uint damagedClientId;
IMPORT uint damagedSpaceId;

/** @brief Players fly missions that you write in text files. This file has what the server and the admins tell the plugin. */
namespace Plugins::Missions
{
	const std::unique_ptr<Global> global = std::make_unique<Global>();

	/** @brief Reads the settings. The mission files are read a moment later, because the server is not ready yet when it starts. */
	void LoadSettings()
	{
		global->config = Serializer::JsonToObject<Config>();
		global->mustLoad = true;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Damage
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds out who has damaged something.
	 * @param damage The damage.
	 * @return The player or the object.
	 */
	static Member GetAttacker(const DamageList& damage)
	{
		const uint ship = damage.get_inflictor_id();
		const auto client = Hk::Client::GetClientIdByShip(ship);
		return client.has_value() ? Member {true, client.value()} : Member {false, ship};
	}

	/**
	 * @brief Finds out with what something was damaged.
	 * @param damage The damage.
	 * @return The kind of weapon, or Any if it was not a weapon.
	 */
	static HitKind GetWeapon(const DamageList& damage)
	{
		switch (damage.get_cause())
		{
			using enum DamageCause;
			case Gun:
				return HitKind::Projectile;
			case MissileTorpedo:
			case CruiseDisrupter:
			case Mine:
			case DummyDisrupter:
			case UnkDisrupter:
				return HitKind::Explosion;
			default:
				return HitKind::Any;
		}
	}

	/**
	 * @brief Called when something is damaged or repaired. Raises an event if it is a player or belongs to a mission.
	 * @param damageList The damage.
	 * @param subObjectId The part that was hit.
	 * @param newHitPoints What is left of it.
	 * @param fate Whether this part breaks off or explodes.
	 */
	void AfterAddDamageEntry(
	    const DamageList** damageList, const ushort& subObjectId, const float& newHitPoints, [[maybe_unused]] const enum DamageEntry::SubObjFate& fate)
	{
		constexpr ushort HULL = 1;
		constexpr ushort POWER = 2;
		const DamageList& damage = **damageList;
		const uint target = damagedSpaceId;
		if (global->missions.empty() || damage.damageEntries.empty() || subObjectId == POWER || (!damagedClientId && !global->objects.contains(target)))
			return;

		Event event {.type = EventType::Hit,
		    .who = damagedClientId ? Member {true, damagedClientId} : Member {false, target},
		    .by = GetAttacker(damage),
		    .surface = HitKind::Hull,
		    .weapon = GetWeapon(damage)};
		if (subObjectId == HULL)
		{
			float current = 0;
			float highest = 0;
			pub::SpaceObj::GetHealth(target, current, highest);
			event.health = highest > 0 ? newHitPoints / highest : 0;
			if (newHitPoints >= current)
				event.type = EventType::Repaired;
			else
				global->attacks[target] = {event.by, newHitPoints <= 0};
		}
		else if (auto* object = ::FindObject(target))
		{
			const auto* equipment = GetEquipment(*object).FindByID(subObjectId);
			if (equipment && newHitPoints >= equipment->GetHitPoints())
				return;
			if (equipment && equipment->GetType() == CEquip::Shield)
				event.surface = HitKind::Shield;
		}
		Raise(std::move(event));
	}

	/**
	 * @brief Called when a ship disappears. Remembers if it was destroyed, because there does not have to be damage before.
	 * @param damage The damage that has destroyed the ship.
	 * @param inspect The ship.
	 * @param kill 1 if the ship was destroyed, and 0 if it disappears for another reason.
	 */
	void ShipDestroyed([[maybe_unused]] DamageList** damage, const DWORD** inspect, const uint& kill)
	{
		const CShip* ship = Hk::Player::CShipFromShipDestroyed(inspect);
		if (kill && ship && !global->missions.empty() && (ship->GetOwnerPlayer() || global->objects.contains(ship->get_id())))
			global->attacks[ship->get_id()].isDeadly = true;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// What players do
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Called when a ship has undocked.
	 * @param base The base.
	 * @param ship The ship.
	 */
	void AfterLaunchComplete(uint& base, uint& ship)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value() && !global->missions.empty())
			Raise({.type = EventType::LaunchComplete, .who = {true, client.value()}, .place = base});
	}

	/**
	 * @brief Called when a ship has come out of a jump gate or a jump hole.
	 * @param system The system.
	 * @param ship The ship.
	 */
	void AfterJumpInComplete(uint& system, uint& ship)
	{
		if (const auto client = Hk::Client::GetClientIdByShip(ship); client.has_value() && !global->missions.empty())
			Raise({.type = EventType::JumpInComplete, .who = {true, client.value()}, .place = system});
	}

	/**
	 * @brief Called after a player has entered a trade lane.
	 * @param client The player.
	 * @param tradelane The ring where they are, and the next one.
	 */
	void AfterGoTradelane(ClientId& client, const XGoTradelane& tradelane)
	{
		for (auto& mission : global->missions)
			EnterTradelane(mission, client, tradelane.iTradelaneSpaceObj1);
	}

	/**
	 * @brief Called when a player has heard a line on the radio. A message is complete after its last line.
	 * @param sender Who has said it.
	 * @param receiver The ship of the player.
	 * @param line The line.
	 * @param result Whether it was heard to its end.
	 */
	void AfterCommComplete([[maybe_unused]] uint& sender, uint& receiver, uint& line, [[maybe_unused]] CommResult& result)
	{
		for (auto& mission : global->missions)
		{
			std::erase_if(mission.comms, [&](const auto& entry) {
				const auto& [name, comm] = entry;
				if (comm.lastLine != line || !comm.receivers.contains(receiver))
					return false;
				Raise({.type = EventType::CommComplete, .who = comm.sender, .place = name, .mission = mission.id});
				return true;
			});
		}
	}

	/**
	 * @brief Called when a player has clicked a button in a dialog.
	 * @param client The player.
	 * @param button The button.
	 */
	void AfterPopupDialog(ClientId& client, uint& button)
	{
		if (!global->missions.empty())
			Raise({.type = EventType::DialogClosed, .who = {true, client}, .button = button});
	}

	/**
	 * @brief Called when a player wants to dock. Missions can forbid it.
	 * @param eventType What the player wants. 0 is docking.
	 * @param ship The ship.
	 * @param target What they want to dock at.
	 * @param unknown1 Not known.
	 * @param unknown2 Not known.
	 * @param client The player.
	 */
	void RequestEvent(const int& eventType, [[maybe_unused]] const uint& ship, const uint& target, [[maybe_unused]] const uint& unknown1,
	    [[maybe_unused]] const ulong& unknown2, ClientId& client)
	{
		constexpr int DOCKING = 0;
		const bool isLocked = eventType == DOCKING && std::ranges::any_of(global->missions, [&](const Mission& mission) {
			const auto player = mission.players.find(client);
			return player != mission.players.end() && player->second.lockedDocks.contains(target);
		});
		if (!isLocked)
			return;
		pub::Player::SendNNMessage(client, pub::GetNicknameId("info_access_denied"));
		global->returnCode = ReturnCode::SkipAll;
	}

	/**
	 * @brief Checks whether a mission has a solar that belongs to a base.
	 * @param definition The mission.
	 * @param base The base.
	 * @return True if that is the case.
	 */
	static bool HasSolarOfBase(const Definition& definition, uint base)
	{
		return std::ranges::any_of(std::views::values(definition.solars), [base](const SolarDefinition& solar) { return solar.base == base; });
	}

	/**
	 * @brief Checks whether there is a solar of a running mission from which players can launch.
	 * @param base The base of the solar.
	 * @return True if that is the case.
	 */
	static bool IsSolarThere(uint base)
	{
		return std::ranges::any_of(global->missions, [base](const Mission& mission) {
			return std::ranges::any_of(mission.objects, [&](const auto& entry) {
				const auto solar = mission.definition->solars.find(entry.first);
				return !entry.second.isShip && solar != mission.definition->solars.end() && solar->second.base == base && Exists(entry.second.id);
			});
		});
	}

	/**
	 * @brief Called when a player undocks. If the station of the mission is gone meanwhile, they appear above the centre of the system, because the server
	 * would crash otherwise.
	 * @param ship The ship.
	 * @param client The player.
	 */
	void PlayerLaunch([[maybe_unused]] const uint& ship, ClientId& client)
	{
		auto& player = Players[client];
		const uint base = player.iExitedBase;
		const auto* info = base ? Universe::get_base(base) : nullptr;
		if (!info || Exists(info->lSpaceObjId) || IsSolarThere(base) ||
		    std::ranges::none_of(global->definitions, [base](const Definition& definition) { return HasSolarOfBase(definition, base); }))
			return;
		player.iExitedBase = 0;
		player.vPosition = {0, 20'000, 0};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Commands
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds the running mission that an admin means, and tells them if there is none.
	 * @param admin The admin.
	 * @param name The nickname of the mission.
	 * @return The mission, or null.
	 */
	static Mission* GetMission(CCmds* admin, const std::string& name)
	{
		auto* mission = FindMission(CreateID(name.c_str()));
		if (!mission)
			admin->Fail(std::format("The mission {} is not running. See missionlist.", name));
		return mission;
	}

	/**
	 * @brief The admin command "missionlist": lists all missions, and what the running ones are doing.
	 * @param admin Who has typed the command.
	 */
	void AdminCmdMissionList(CCmds* admin)
	{
		for (const auto& definition : global->definitions)
		{
			const auto* mission = FindMission(CreateID(definition.nickname.c_str()));
			if (!mission)
			{
				admin->Print("INFO", std::format("{}: {}", definition.nickname, global->offers.contains(&definition) ? "is offered" : "is not running"));
				continue;
			}
			std::string triggers;
			for (const auto& active : mission->triggers)
			{
				if (!active.isOver)
					triggers += (triggers.empty() ? "" : ", ") + active.trigger->nickname;
			}
			admin->Print("INFO",
			    std::format("{}: is running with {} and {}, and waits for {}",
			        definition.nickname,
			        CountOf(mission->players.size(), "player"),
			        CountOf(mission->objects.size(), "object"),
			        triggers.empty() ? "nothing" : triggers));
		}
		admin->Print("OK", CountOf(global->definitions.size(), "mission"));
	}

	/**
	 * @brief The admin command "missionstart": starts a mission.
	 * @param admin Who has typed the command.
	 * @param mission The nickname of the mission.
	 */
	void AdminCmdMissionStart(CCmds* admin, const std::wstring& mission)
	{
		const std::string name = ToNarrow(mission);
		const auto* definition = FindDefinition(CreateID(name.c_str()));
		if (!definition)
			admin->Fail(std::format("There is no mission {}. See missionlist.", name));
		else if (!StartMission(*definition))
			admin->Fail(std::format("The mission {} is running already.", name));
		else
			admin->Print("OK", std::format("Started {}.", definition->nickname));
	}

	/**
	 * @brief The admin command "missionstop": ends a mission. Nobody wins or loses it.
	 * @param admin Who has typed the command.
	 * @param name The nickname of the mission.
	 */
	void AdminCmdMissionStop(CCmds* admin, const std::wstring& name)
	{
		auto* mission = GetMission(admin, ToNarrow(name));
		if (!mission)
			return;
		const std::string nickname = mission->definition->nickname;
		EndMission(*mission);
		admin->Print("OK", std::format("Ended {}.", nickname));
	}

	/**
	 * @brief Switches a trigger of a running mission on or off for an admin.
	 * @param admin Who has typed the command.
	 * @param name The nickname of the mission.
	 * @param trigger The nickname of the trigger.
	 * @param isStart Whether to switch it on.
	 */
	static void SwitchTrigger(CCmds* admin, const std::string& name, const std::string& trigger, bool isStart)
	{
		auto* mission = GetMission(admin, name);
		if (!mission)
			return;
		const uint id = CreateID(trigger.c_str());
		const auto found = mission->definition->triggers.find(id);
		if (found == mission->definition->triggers.end())
		{
			admin->Fail(std::format("The mission {} has no trigger {}.", mission->definition->nickname, trigger));
			return;
		}
		if (isStart)
			ActivateTrigger(*mission, id);
		else
			DeactivateTrigger(*mission, id);
		admin->Print("OK", std::format("Switched {} {}.", found->second.nickname, isStart ? "on" : "off"));
	}

	/**
	 * @brief The admin command "triggerstart": switches a trigger of a running mission on.
	 * @param admin Who has typed the command.
	 * @param name The nickname of the mission.
	 * @param trigger The nickname of the trigger.
	 */
	void AdminCmdTriggerStart(CCmds* admin, const std::wstring& name, const std::wstring& trigger)
	{
		SwitchTrigger(admin, ToNarrow(name), ToNarrow(trigger), true);
	}

	/**
	 * @brief The admin command "triggerstop": switches a trigger of a running mission off.
	 * @param admin Who has typed the command.
	 * @param name The nickname of the mission.
	 * @param trigger The nickname of the trigger.
	 */
	void AdminCmdTriggerStop(CCmds* admin, const std::wstring& name, const std::wstring& trigger)
	{
		SwitchTrigger(admin, ToNarrow(name), ToNarrow(trigger), false);
	}

	const std::vector adminCommands = {
	    AdminCommand(
	        RIGHT_EVENTMODE, L"missionlist", L"", AdminCmdMissionList, L"Lists the missions from the mission files, and what the running ones wait for."),
	    AdminCommand(RIGHT_EVENTMODE, L"missionstart", L"<mission>", AdminCmdMissionStart, L"Starts a mission from the mission files."),
	    CannotBeUndone(AdminCommand(RIGHT_EVENTMODE, L"missionstop", L"<mission>", AdminCmdMissionStop, L"Ends a mission. Its ships and stations disappear.")),
	    AdminCommand(RIGHT_EVENTMODE, L"triggerstart", L"<mission> <trigger>", AdminCmdTriggerStart, L"Switches a trigger of a running mission on."),
	    AdminCommand(RIGHT_EVENTMODE, L"triggerstop", L"<mission> <trigger>", AdminCmdTriggerStop, L"Switches a trigger of a running mission off."),
	};

	const std::vector<Timer> timers = {{CountLifeTimes, 1}};
} // namespace Plugins::Missions

using namespace Plugins::Missions;

DefaultDllMainSettings(LoadSettings);

/**
 * @brief Tells FLHook about the plugin: its name, settings, commands and hooks.
 * @param info What FLHook gets to know about the plugin.
 */
extern "C" EXPORT void ExportPluginInfo(PluginInfo* info)
{
	info->SetName("Missions");
	info->SetShortName("missions");
	info->SetDescription("Players fly missions that you write in text files, similar to the missions of the story: with NPCs, stations, dialogs and rewards. "
	                     "They find them in space or on the mission boards of bases.");
	info->SetSettings<Config>();
	info->SetAdminCommands(&adminCommands);
	info->SetTimers(&timers);
	info->SetReturnCode(&global->returnCode);

	using enum HookedCall;
	using enum HookStep;
	info->AddHook(FLHook__LoadSettings, &LoadSettings, After);
	info->AddHook(IServerImpl__Update, &Update, After);
	info->AddHook(IEngine__AddDamageEntry, &AfterAddDamageEntry, After);
	info->AddHook(IEngine__ShipDestroyed, &ShipDestroyed);
	info->AddHook(IServerImpl__LaunchComplete, &AfterLaunchComplete, After);
	info->AddHook(IServerImpl__JumpInComplete, &AfterJumpInComplete, After);
	info->AddHook(IServerImpl__GoTradelane, &AfterGoTradelane, After);
	info->AddHook(IServerImpl__CommComplete, &AfterCommComplete, After);
	info->AddHook(IServerImpl__PopupDialog, &AfterPopupDialog, After);
	info->AddHook(IServerImpl__RequestEvent, &RequestEvent);
	info->AddHook(IServerImpl__PlayerLaunch, &PlayerLaunch);
	info->AddHook(IServerImpl__MissionResponse, &MissionResponse);
	info->AddHook(IServerImpl__AbortMission, &AbortMission);
	info->AddHook(IClientImpl__Send_FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER, &AfterSendOffer, After);
	info->AddHook(IClientImpl__Send_FLPACKET_SERVER_GFCOMPLETEMISSIONCOMPUTERLIST, &CompleteBoard);
}
