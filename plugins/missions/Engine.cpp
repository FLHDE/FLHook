#include "Missions.hpp"

/** @brief Runs the missions: finds out what has happened, and lets the triggers react to it. */
namespace Plugins::Missions
{
	/** @brief Finds the time. */
	mstime GetNow()
	{
		return Hk::Time::GetUnixMiliseconds();
	}

	/** @brief Writes down that something has happened. */
	void Raise(Event event)
	{
		global->events.push_back(std::move(event));
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Missions and triggers
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Checks whether a name is the one of a mission or a trigger.
	 * @param object The mission or the trigger.
	 * @param name The name.
	 * @return True if that is the case.
	 */
	template<typename T>
	static bool HasName(const T& object, uint name)
	{
		return CreateID(object.nickname.c_str()) == name;
	}

	/** @brief Finds a mission in the files. */
	const Definition* FindDefinition(uint name)
	{
		const auto found = std::ranges::find_if(global->definitions, [name](const auto& definition) { return HasName(definition, name); });
		return found != global->definitions.end() ? &*found : nullptr;
	}

	/** @brief Finds a running mission. */
	Mission* FindMission(uint name)
	{
		const auto found =
		    std::ranges::find_if(global->missions, [name](const auto& mission) { return !mission.isOver && HasName(*mission.definition, name); });
		return found != global->missions.end() ? &*found : nullptr;
	}

	/**
	 * @brief Writes in the console what a mission does, if the settings want it.
	 * @param mission The mission.
	 * @param text What it does.
	 */
	static void Log(const Mission& mission, const std::string& text)
	{
		if (global->config.showTriggers)
			Console::ConInfo(std::format("Mission {}: {}", mission.definition->nickname, text));
	}

	/** @brief Starts a mission. */
	Mission* StartMission(const Definition& definition)
	{
		if (FindMission(CreateID(definition.nickname.c_str())))
			return nullptr;

		Mission& mission = global->missions.emplace_back();
		mission.definition = &definition;
		mission.id = ++global->lastMission;
		Log(mission, "starts.");
		for (const uint name : definition.triggersInOrder)
		{
			if (definition.triggers.at(name).isActiveAtStart)
				ActivateTrigger(mission, name);
		}
		return &mission;
	}

	/** @brief Ends a mission at once. */
	void EndMission(Mission& mission)
	{
		Log(mission, "is over.");
		mission.isOver = true;
		while (!mission.players.empty())
			RemovePlayer(mission, mission.players.begin()->first);
		for (const auto& object : std::views::values(mission.objects))
		{
			global->objects.erase(object.id);
			global->attacks.erase(object.id);
			if (!global->lifeTimes.contains(object.id) && Exists(object.id))
				pub::SpaceObj::Destroy(object.id, DestroyType::VANISH);
		}
		OfferAgain(mission);
		std::erase_if(global->missions, [&mission](const auto& other) { return &other == &mission; });
	}

	/** @brief Activates a trigger. */
	void ActivateTrigger(Mission& mission, uint name, const Member& branch)
	{
		const auto found = mission.definition->triggers.find(name);
		if (found == mission.definition->triggers.end())
		{
			Console::ConWarn(std::format("The mission {} has no trigger with this name.", mission.definition->nickname));
			return;
		}

		const Trigger& trigger = found->second;
		const auto isSame = [&](const ActiveTrigger& active) {
			return active.trigger == &trigger && active.branch == branch && !active.isOver;
		};
		if ((!branch.id && mission.finished.contains(&trigger)) || std::ranges::any_of(mission.triggers, isSame))
			return;
		Log(mission, std::format("{} is active.", trigger.nickname));
		mission.triggers.push_back({.trigger = &trigger, .branch = branch});
	}

	/** @brief Switches off a trigger. */
	void DeactivateTrigger(Mission& mission, uint name, const Member& branch)
	{
		for (auto& active : mission.triggers)
		{
			if (active.isOver || !HasName(*active.trigger, name) || (branch.id && active.branch != branch))
				continue;
			Log(mission, std::format("{} is not active any more.", active.trigger->nickname));
			active.isOver = true;
		}
	}

	/**
	 * @brief Lets a trigger do what it has to.
	 * @param mission The mission.
	 * @param active The trigger. Its condition is met.
	 * @param activator Who has met it.
	 */
	static void Execute(Mission& mission, ActiveTrigger& active, const Member& activator)
	{
		const Trigger& trigger = *active.trigger;
		const char* who = activator.isPlayer ? "a player" : "an object";
		Log(mission,
		    activator.id ? std::format("{} was triggered by {} ({}).", trigger.nickname, who, activator.id)
		                 : std::format("{} was triggered.", trigger.nickname));

		// All of this comes first, because the actions can activate and deactivate this trigger as well
		if (trigger.repetition == Repetition::Auto && !active.branch.id)
		{
			active.count = 0;
			active.end.reset();
		}
		else
			active.isOver = true;
		if (trigger.repetition == Repetition::Off && !active.branch.id)
			mission.finished.insert(&trigger);

		for (const auto& action : trigger.actions)
			action(mission, activator);
	}

	/**
	 * @brief Shows an event to all triggers of a mission.
	 * @param mission The mission.
	 * @param event The event.
	 * @param onlyNew Whether only those are checked that were not checked yet.
	 */
	static void CheckTriggers(Mission& mission, const Event& event, bool onlyNew = false)
	{
		// Triggers that get active meanwhile do not get to see this event
		std::vector<ActiveTrigger*> triggers;
		for (auto& active : mission.triggers)
		{
			if (!onlyNew || active.isNew)
				triggers.push_back(&active);
		}

		for (auto* active : triggers)
		{
			if (active->isOver || mission.isOver || !active->trigger->condition)
				continue;
			active->isNew = active->isNew && event.type != EventType::Check;
			if (const auto activator = active->trigger->condition(mission, *active, event))
				Execute(mission, *active, *activator);
		}
	}

	/**
	 * @brief Ends all branches of triggers that are for a player or an object.
	 * @param mission The mission.
	 * @param member The player or the object.
	 */
	static void EndBranches(Mission& mission, const Member& member)
	{
		for (auto& active : mission.triggers)
			active.isOver = active.isOver || active.branch == member;
	}

	/**
	 * @brief Calls a function for all missions that are running now, but not for those that it starts itself.
	 * @param function The function.
	 */
	static void ForMissions(const std::function<void(Mission&)>& function)
	{
		std::vector<Mission*> missions;
		for (auto& mission : global->missions)
			missions.push_back(&mission);
		for (auto* mission : missions)
		{
			if (!mission->isOver)
				function(*mission);
		}
	}

	/**
	 * @brief Lets all missions react to an event.
	 * @param event The event.
	 */
	static void Process(const Event& event)
	{
		ForMissions([&event](Mission& mission) {
			CheckTriggers(mission, event);

			// Only now, because the conditions need to know who it was
			if (event.type == EventType::CommComplete && event.mission == mission.id)
				ContinueDialogs(mission, event.place);
			if (event.type == EventType::LeaveMission && event.mission == mission.id && !mission.players.contains(event.who.id))
				EndBranches(mission, event.who);
			if (event.type == EventType::LeaveServer)
			{
				RemovePlayer(mission, event.who.id);
				mission.popUps.erase(event.who.id);
				EndBranches(mission, event.who);
			}
			if (event.type == EventType::Destroyed && !event.who.isPlayer)
			{
				RemoveObject(mission, event.who.id);
				EndBranches(mission, event.who);
			}
		});

		if (event.type == EventType::Destroyed && !event.who.isPlayer)
		{
			global->objects.erase(event.who.id);
			global->attacks.erase(event.who.id);
			global->lifeTimes.erase(event.who.id);
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// What has happened
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Finds out what a player is doing.
	 * @param client The player.
	 * @return The state.
	 */
	static PlayerState GetState(ClientId client)
	{
		PlayerState state;
		if (!IsPlaying(client))
			return state;
		state.isOnline = true;
		pub::Player::GetBase(client, state.base);
		pub::Player::GetShip(client, state.ship);
		pub::Player::GetSystem(client, state.system);
		state.group = Players.GetGroupID(client);
		if (state.group)
		{
			for (const auto& member : Hk::Player::GetGroupMembers(client).value_or(std::vector<GroupMember> {}))
			{
				if (member.client != client)
					state.others.push_back(member.client);
			}
		}
		return state;
	}

	/**
	 * @brief Takes the last attack on something from the list.
	 * @param object The object, which does not exist any more.
	 * @return The attack.
	 */
	static Attack TakeAttack(uint object)
	{
		const auto found = global->attacks.find(object);
		const Attack attack = found != global->attacks.end() ? found->second : Attack {};
		global->attacks.erase(object);
		return attack;
	}

	/**
	 * @brief Raises the events for a player whose ship is gone.
	 * @param player The player.
	 * @param before What they were doing before.
	 * @param now What they are doing now.
	 * @return How it has happened.
	 */
	static Way RaiseLeavingSpace(const Member& player, const PlayerState& before, const PlayerState& now)
	{
		const Attack attack = TakeAttack(before.ship);
		Way way = Way::Jump;
		if (attack.isDeadly)
			way = Way::Explode;
		else if (!now.isOnline)
			way = Way::Vanish;
		else if (now.base)
			way = Way::Dock;

		Raise({.type = EventType::SpaceExit, .who = player, .place = before.system, .way = way});
		if (way != Way::Jump) // The ship still exists then, only in another system
		{
			const bool isDestroyed = way == Way::Explode;
			Raise({.type = EventType::Destroyed, .who = player, .by = isDestroyed ? attack.attacker : Member {}, .way = isDestroyed ? way : Way::Vanish});
		}
		return way;
	}

	/**
	 * @brief Compares what a player is doing with what they were doing the last time, and raises events for the differences.
	 * @param client The player.
	 */
	static void FindEvents(ClientId client)
	{
		PlayerState& before = global->players[client];
		if (!before.isOnline && !IsPlaying(client))
			return;
		PlayerState now = GetState(client);
		now.arrival = before.arrival;
		const Member player {true, client};

		if (before.ship && before.ship != now.ship)
			now.arrival = RaiseLeavingSpace(player, before, now);
		if (before.base && before.base != now.base)
		{
			Raise({.type = EventType::BaseExit, .who = player, .place = before.base});
			now.arrival = Way::Launch;
		}
		if (now.base && before.base != now.base)
			Raise({.type = EventType::BaseEnter, .who = player, .place = now.base});
		if (now.ship && before.ship != now.ship)
		{
			const bool isKnown = now.arrival == Way::Jump || now.arrival == Way::Launch;
			Raise({.type = EventType::SpaceEnter, .who = player, .place = now.system, .way = isKnown ? now.arrival : Way::Spawn});
		}

		if (before.group && before.group != now.group)
			Raise({.type = EventType::LeaveGroup, .who = player, .others = before.others});
		if (now.group && before.group != now.group)
			Raise({.type = EventType::JoinGroup, .who = player, .others = now.others});

		if (!now.isOnline)
			Raise({.type = EventType::LeaveServer, .who = player});
		before = now.isOnline ? std::move(now) : PlayerState {};
	}

	/**
	 * @brief Raises events for the objects of a mission that do not exist any more.
	 * @param mission The mission.
	 */
	static void FindDestroyedObjects(const Mission& mission)
	{
		for (const auto& object : std::views::values(mission.objects))
		{
			if (Exists(object.id))
				continue;
			const Attack attack = TakeAttack(object.id);
			Raise({.type = EventType::Destroyed,
			    .who = {false, object.id},
			    .by = attack.isDeadly ? attack.attacker : Member {},
			    .way = attack.isDeadly ? Way::Explode : Way::Vanish});
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Updates
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/** @brief Reads the mission files, and starts the missions that are active at the start. All running missions end. */
	static void Load()
	{
		while (!global->missions.empty())
			EndMission(global->missions.front());
		global->events.clear();
		global->offers.clear();
		global->definitions = ReadMissions(global->config.folder);
		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
			global->players[client] = GetState(client);

		for (const auto& definition : global->definitions)
		{
			if (definition.IsOffered())
				OfferMission(definition);
			else if (definition.startsAtOnce)
				StartMission(definition);
		}
		if (!global->definitions.empty())
			Console::ConInfo(std::format("Loaded {}, {} of them started.", CountOf(global->definitions.size(), "mission"), global->missions.size()));
	}

	/** @brief Called for each update of the server. */
	void Update()
	{
		if (std::exchange(global->mustLoad, false))
			Load();
		if (global->definitions.empty())
			return;

		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
			FindEvents(client);
		ForMissions(FindDestroyedObjects);

		// What these events lead to is processed the next time
		for (const auto& event : std::exchange(global->events, {}))
			Process(event);

		constexpr mstime INTERVAL = 100;
		const mstime now = GetNow();
		const bool isRegularCheck = now - global->lastCheck >= INTERVAL;
		if (isRegularCheck)
			global->lastCheck = now;
		ForMissions([isRegularCheck](Mission& mission) {
			CheckTriggers(mission, {}, !isRegularCheck);
			if (isRegularCheck)
			{
				ContinueDialogs(mission, 0);
				ContinueOrders(mission);
				UpdateObjectives(mission);
			}
			std::erase_if(mission.triggers, [](const auto& active) { return active.isOver; });
		});

		for (auto mission = global->missions.begin(); mission != global->missions.end();)
		{
			auto& current = *mission++;
			if (current.isOver)
				EndMission(current);
		}
	}
} // namespace Plugins::Missions
