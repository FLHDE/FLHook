#include "Missions.hpp"

/** @brief Creates the solars and NPCs of missions, and lets them disappear. */
namespace Plugins::Missions
{
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Names and looks
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Creates a name from several texts, one after the other.
	 * @param format The text with the places for the others, for example "%s0 %s1".
	 * @param texts The numbers of the texts.
	 * @return The name.
	 */
	static FmtStr JoinTexts(uint format, const std::vector<uint>& texts)
	{
		FmtStr name(0, nullptr);
		name.begin_mad_lib(format);
		for (const uint text : texts)
			name.append_string(text);
		name.end_mad_lib();
		return name;
	}

	/**
	 * @brief Creates a reputation with a name.
	 * @param formation The name of the formation. It is shown instead of the pilot on the scanner.
	 * @param name The name of the solar or of the pilot.
	 * @param faction The nickname of the faction. It can be empty.
	 * @return The reputation.
	 */
	static int CreateReputation(const FmtStr& formation, const FmtStr& name, const std::string& faction)
	{
		int reputation = 0;
		pub::Reputation::Alloc(reputation, formation, name);
		uint group = UINT_MAX;
		pub::Reputation::GetReputationGroup(group, faction.c_str());
		if (!faction.empty() && group != UINT_MAX)
			pub::Reputation::SetAffiliation(reputation, group);
		return reputation;
	}

	/**
	 * @brief Chooses one of several things.
	 * @param all All of them. There has to be at least one.
	 * @return One of them.
	 */
	template<typename T>
	static const T& ChooseAny(const std::vector<T>& all)
	{
		return all[Hk::Math::RandomInt(0, static_cast<int>(all.size()) - 1)];
	}

	/**
	 * @brief Chooses one of several texts.
	 * @param range The first and the last one.
	 * @return The number of the text, or 0 if there is none.
	 */
	static uint ChooseText(const std::pair<int, int>& range)
	{
		return range.second >= range.first ? Hk::Math::RandomInt(range.first, range.second) : 0;
	}

	/**
	 * @brief Decides who the pilot of an NPC is. What is not in the mission file is a random one of the faction.
	 * @param npc The NPC.
	 * @param info Receives the voice, the look and the name.
	 */
	static void ChoosePilot(const NpcDefinition& npc, pub::SpaceObj::ShipInfo& info)
	{
		const Pilots& pilots = GetPilots(npc.faction);
		const auto countMen = static_cast<int>(pilots.voicesOfMen.size());
		const auto countWomen = static_cast<int>(pilots.voicesOfWomen.size());
		bool isWoman = std::ranges::find(pilots.voicesOfWomen, npc.voice) != pilots.voicesOfWomen.end();
		info.iPilotVoice = npc.voice;
		if (!npc.voice && countMen + countWomen > 0)
		{
			isWoman = Hk::Math::RandomInt(1, countMen + countWomen) > countMen;
			info.iPilotVoice = ChooseAny(isWoman ? pilots.voicesOfWomen : pilots.voicesOfMen);
		}

		const auto& costumes = isWoman ? pilots.women : pilots.men;
		info.costume = npc.costume;
		if (!npc.costume.head && !npc.costume.body && !costumes.empty())
			info.costume = ChooseAny(costumes);

		constexpr uint TWO_PARTS = 16163;   // "%s0 %s1"
		constexpr uint THREE_PARTS = 16162; // "%s0 %s1 %s2"
		constexpr uint LARGE_SHIPS = OBJ_GUNBOAT | OBJ_CRUISER | OBJ_TRANSPORT | OBJ_CAPITAL | OBJ_MINING;
		const auto* ship = Archetype::GetShip(info.shipArchetype);
		const uint nameOfShip = ChooseText(pilots.largeShips);
		const uint firstName = ChooseText(isWoman ? pilots.namesOfWomen : pilots.namesOfMen);
		const uint lastName = ChooseText(pilots.lastNames);
		FmtStr name = CreateText(npc.text && !npc.hasNameOfShip ? npc.text : ship->iIdsName);
		if (npc.text || npc.hasNameOfShip)
			; // it is that
		else if (ship->iArchType & LARGE_SHIPS && nameOfShip && pilots.nameOfLargeShips)
			name = JoinTexts(THREE_PARTS, {ship->iIdsName, static_cast<uint>(pilots.nameOfLargeShips), nameOfShip});
		else if (ship->iArchType & LARGE_SHIPS && nameOfShip)
			name = JoinTexts(TWO_PARTS, {ship->iIdsName, nameOfShip});
		else if (!(ship->iArchType & LARGE_SHIPS) && firstName && lastName)
			name = JoinTexts(TWO_PARTS, {firstName, lastName});
		info.iRep = CreateReputation(CreateText(0), name, npc.faction);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Solars
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Adds something new to a mission.
	 * @param mission The mission.
	 * @param name Its name.
	 * @param labels Its labels.
	 * @param object What was created.
	 */
	static void AddObject(Mission& mission, uint name, const std::vector<uint>& labels, const SpaceObject& object)
	{
		mission.objects[name] = object;
		global->objects.insert(object.id);
		for (const uint label : labels)
			AddLabel(mission, {false, object.id}, label);
	}

	/**
	 * @brief Sends the players in a system how something feels about them, because it would be shown as neutral at first.
	 * @param system The system.
	 * @param reputation The reputation of the new solar.
	 */
	static void ShowAttitude(uint system, int reputation)
	{
		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
		{
			if (!GetSpaceId({true, client}) || Players[client].systemId != system)
				continue;
			float attitude = 0;
			pub::Reputation::GetAttitude(reputation, Players[client].iReputation, attitude);
			pub::Reputation::SetAttitude(reputation, Players[client].iReputation, attitude);
		}
	}

	void SpawnSolar(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation)
	{
		const SolarDefinition& solar = mission.definition->solars.at(name);
		if (mission.objects.contains(name) || !solar.archetype || !solar.place.system)
			return;

		pub::SpaceObj::SolarInfo info {};
		info.iFlag = 4;
		info.iArchId = solar.archetype;
		info.iLoadoutId = solar.loadout;
		info.iHitPointsLeft = solar.hitPoints;
		info.systemId = solar.place.system;
		info.vPos = position.value_or(solar.place.position);
		info.mOrientation = EulerMatrix(rotation.value_or(solar.place.rotation));
		info.Costume = solar.costume;
		info.iVoiceId = solar.voice;
		info.baseId = solar.base;
		info.iRep = CreateReputation(CreateText(solar.text), CreateText(solar.text), solar.faction);

		// No other solar may ever have had this name, because destroyed ones still exist
		const std::string number = std::format(":{}", ++global->createdSolars);
		const std::string nickname = mission.definition->nickname + ":" + solar.nickname;
		strcpy_s(info.cNickName, (nickname.substr(0, sizeof(info.cNickName) - 1 - number.size()) + number).c_str());

		const uint id = Hk::Solar::Create(info);
		if (!id)
		{
			Console::ConWarn(std::format("The solar {} can't be created.", nickname));
			return;
		}
		if (!solar.pilot.empty())
			Hk::Personalities::SetPilot(id, solar.pilot, "NOTHING");
		if (!Archetype::GetSolar(solar.archetype)->bDestructible)
			pub::SpaceObj::SetInvincible2(id, true, true, 0.999f); // Without this, its equipment can still be destroyed
		ShowAttitude(solar.place.system, info.iRep);
		AddObject(mission, name, solar.labels, {.id = id, .system = solar.place.system});
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// NPCs
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	const ShipDefinition* FindShipDefinition(const Definition& definition, uint name)
	{
		const auto ship = definition.ships.find(name);
		return ship != definition.ships.end() ? &ship->second : GetShipOfGame(name);
	}

	/**
	 * @brief Decides how an NPC behaves.
	 * @param ship The ship.
	 * @param stateGraph The behaviour, for example "FIGHTER".
	 * @param type Whether it is on its own or follows a leader.
	 * @param personality How it flies and fights.
	 */
	static void SetBehaviour(uint ship, const std::string& stateGraph, pub::StateGraph::Type type, const pub::AI::Personality& personality)
	{
		pub::AI::SetPersonalityParams parameters;
		parameters.iStateGraph = pub::StateGraph::get_state_graph(stateGraph.c_str(), type);
		parameters.bStateId = true;
		parameters.pContentCallback = nullptr;
		parameters.pDirectiveCallback = nullptr;
		parameters.personality = personality;
		pub::AI::SubmitState(ship, &parameters);
	}

	/**
	 * @brief Changes whether an NPC is on its own or follows a leader.
	 * @param mission The mission.
	 * @param name The name of the NPC.
	 * @param leader The ship of the leader. If this is its own ship, it does not follow anybody.
	 * @param place Its place in the formation.
	 */
	static void Follow(Mission& mission, uint name, uint leader, const Vector& place)
	{
		auto& object = mission.objects.at(name);
		const auto* ship = FindShipDefinition(*mission.definition, mission.definition->npcs.at(name).ship);
		pub::AI::Personality personality;
		if (!ship || !pub::AI::get_personality(object.id, personality))
			return;

		pub::AI::DirectiveCancelOp cancel;
		pub::AI::SubmitDirective(object.id, &cancel);
		SetBehaviour(object.id, ship->stateGraph, leader == object.id ? pub::StateGraph::TYPE_STANDARD : pub::StateGraph::TYPE_ESCORT, personality);
		pub::AI::update_formation_state(object.id, leader, place);
		Hk::Npcs::SetWing(object.id, leader); // so that they also dock together
		object.leader = leader;
		if (const auto lifeTime = global->lifeTimes.find(object.id); lifeTime != global->lifeTimes.end())
			lifeTime->second.leader = leader;
	}

	/**
	 * @brief Finds the place where a ship begins to launch from something.
	 * @param origin The station, gate or ship.
	 * @param position Receives the position.
	 * @param rotation Receives the rotation.
	 * @return True if a ship can launch there.
	 */
	static bool GetLaunchPlace(uint origin, Vector& position, Matrix& rotation)
	{
		const auto* object = ::FindObject(origin);
		if (!object)
			return false;
		const auto* archetype = static_cast<const Archetype::EqObj*>(object->get_archetype());
		if (archetype->iArchType & (OBJ_DOCKING_RING | OBJ_JUMP_GATE | OBJ_JUMP_HOLE | OBJ_AIRLOCK_GATE))
		{
			pub::SpaceObj::GetLocation(origin, position, rotation);
			return true;
		}
		return !archetype->dockInfo.empty() && object->launch_pos(position, rotation, 0);
	}

	/**
	 * @brief Lets a new ship launch from something.
	 * @param ship The ship. It is at the place from GetLaunchPlace.
	 * @param origin The station, gate or ship.
	 */
	static void Launch(uint ship, uint origin)
	{
		uint type = 0;
		pub::SpaceObj::GetType(origin, type);
		if (type & OBJ_DOCKING_RING)
			pub::SpaceObj::Launch(ship, origin, 0);
		else if (type & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE | OBJ_AIRLOCK_GATE))
			pub::SpaceObj::JumpIn(ship, origin);
		else
		{
			// Not its centre has to be at the dock, but the point with which it is mounted there
			Vector position;
			Vector mount;
			Matrix rotation;
			Matrix rotationOfMount;
			uint system = 0;
			pub::SpaceObj::GetSystem(ship, system);
			pub::SpaceObj::GetLocation(ship, position, rotation);
			if (pub::SpaceObj::GetHardpoint(ship, "hpmount", &mount, &rotationOfMount) == 0)
			{
				position = {2 * position.x - mount.x, 2 * position.y - mount.y, 2 * position.z - mount.z};
				pub::SpaceObj::Relocate(ship, system, position, rotation);
			}

			pub::AI::DirectiveLaunchOp launch;
			launch.iFireWeapons = 0;
			launch.iLaunchFromObject = origin;
			launch.x10 = 0; // the number of the dock
			launch.x14 = 1;
			pub::AI::SubmitDirective(ship, &launch);
		}
	}

	uint SpawnShip(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation)
	{
		const NpcDefinition& npc = mission.definition->npcs.at(name);
		const auto* ship = FindShipDefinition(*mission.definition, npc.ship);
		if (mission.objects.contains(name) || !ship || !npc.place.system)
			return 0;
		auto personality = Hk::Personalities::GetPersonality(ship->pilot);
		if (personality.has_error())
		{
			Console::ConWarn(std::format("The mission {} can't create an NPC, because there is no pilot {}.", mission.definition->nickname, ship->pilot));
			return 0;
		}
		if (const auto job = Hk::Personalities::GetJob(npc.job); job.has_value())
			personality.value().Job = job.value();

		pub::SpaceObj::ShipInfo info;
		memset(&info, 0, sizeof(info));
		info.iFlag = 1;
		info.iSystem = npc.place.system;
		info.shipArchetype = ship->archetype;
		info.iLoadout = ship->loadout;
		info.iHealth = npc.hitPoints;
		info.iLevel = ship->level;
		info.vPos = position.value_or(npc.place.position);
		info.mOrientation = EulerMatrix(rotation.value_or(npc.place.rotation));
		const uint origin = position ? 0 : FindObject(mission, npc.origin);
		const bool isLaunch = GetLaunchPlace(origin, info.vPos, info.mOrientation);
		ChoosePilot(npc, info);

		uint id = 0;
		pub::System::LoadSystem(info.iSystem);
		pub::SpaceObj::Create(id, info);
		if (!id)
		{
			Console::ConWarn(std::format("The mission {} can't create an NPC.", mission.definition->nickname));
			return 0;
		}
		SetBehaviour(id, ship->stateGraph, pub::StateGraph::TYPE_STANDARD, personality.value());
		pub::AI::DirectiveCancelOp cancel;
		pub::AI::SubmitDirective(id, &cancel);
		pub::AI::update_formation_state(id, id, {0, 0, 0});
		(void)Hk::Npcs::AddToTraffic(id);
		if (isLaunch)
			Launch(id, origin);
		AddObject(mission, name, npc.labels, {.id = id, .isShip = true, .system = info.iSystem});
		return id;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Formations
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	void FormUp(Mission& mission, uint formation, const std::vector<uint>& names)
	{
		std::vector<uint> ships;
		std::ranges::copy_if(names, std::back_inserter(ships), [&mission](uint name) {
			const auto object = mission.objects.find(name);
			return object != mission.objects.end() && object->second.isShip && Exists(object->second.id);
		});
		const auto& places = GetFormation(formation);
		for (size_t i = 0; i < std::min(places.size(), ships.size()); i++)
			Follow(mission, ships[i], mission.objects.at(ships[0]).id, places[i]);
	}

	void BreakFormation(Mission& mission, uint ship)
	{
		const auto* object = FindCreatedObject(mission, ship);
		if (!object || !object->second.isShip)
			return;
		const uint leader = object->second.leader;
		for (auto& [name, other] : mission.objects)
		{
			const bool isFollower = leader == ship && other.leader == leader;
			if (!isFollower && other.id != ship)
				continue;
			if (Exists(other.id))
				Follow(mission, name, other.id, {0, 0, 0});
			other.leader = 0;
			if (const auto lifeTime = global->lifeTimes.find(other.id); lifeTime != global->lifeTimes.end())
				lifeTime->second.leader = 0;
		}
	}

	uint SpawnFormation(Mission& mission, uint name, const std::optional<Vector>& position, const std::optional<Vector>& rotation)
	{
		const FormationDefinition& formation = mission.definition->formations.at(name);
		const auto& places = GetFormation(formation.formation);
		std::optional<Vector> centre = position;
		std::optional<Vector> direction = rotation;
		if (formation.place && !centre)
			centre = formation.place->position;
		if (formation.place && !direction)
			direction = formation.place->rotation;
		const Matrix matrix = EulerMatrix(direction.value_or(Vector {0, 0, 0}));

		std::vector<uint> ships;
		for (const uint ship : formation.ships)
		{
			if (ships.size() >= places.size())
				break;
			std::optional<Vector> own; // Without a place, each ship is where it would be without the formation
			if (centre)
			{
				const Vector& place = places[ships.size()];
				own = Vector {centre->x + matrix.data[0][0] * place.x + matrix.data[0][1] * place.y + matrix.data[0][2] * place.z,
				    centre->y + matrix.data[1][0] * place.x + matrix.data[1][1] * place.y + matrix.data[1][2] * place.z,
				    centre->z + matrix.data[2][0] * place.x + matrix.data[2][1] * place.y + matrix.data[2][2] * place.z};
			}
			if (SpawnShip(mission, ship, own, direction))
				ships.push_back(ship);
		}
		if (ships.empty())
			return 0;
		FormUp(mission, formation.formation, ships);
		return mission.objects.at(ships[0]).id;
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Life times
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	void SetLifeTime(uint object, float seconds)
	{
		if (seconds < 0)
		{
			global->lifeTimes.erase(object);
			return;
		}
		uint leader = 0;
		for (auto& mission : global->missions)
		{
			if (const auto* created = FindCreatedObject(mission, object))
				leader = created->second.leader;
		}
		global->lifeTimes[object] = {seconds, seconds, leader};
	}

	/**
	 * @brief Checks whether a player is near something.
	 * @param object The object.
	 * @return True if that is the case.
	 */
	static bool IsPlayerNear(uint object)
	{
		constexpr float NEAR_DISTANCE = 10'000;
		uint system = 0;
		Vector position;
		Matrix rotation;
		pub::SpaceObj::GetSystem(object, system);
		pub::SpaceObj::GetLocation(object, position, rotation);
		for (uint client = 1; client <= MAX_CLIENT_ID; client++)
		{
			const auto* ship = FindShip(GetSpaceId({true, client}));
			if (ship && ship->iSystem == system && Hk::Math::Distance3D(ship->get_position(), position) <= NEAR_DISTANCE)
				return true;
		}
		return false;
	}

	void CountLifeTimes()
	{
		std::set<uint> disappearing; // objects, and leaders of formations
		for (auto& [object, lifeTime] : global->lifeTimes)
		{
			if (!Exists(object))
				continue;
			lifeTime.left = IsPlayerNear(object) ? lifeTime.total : lifeTime.left - 1;
			if (lifeTime.left <= 0)
				disappearing.insert(lifeTime.leader ? lifeTime.leader : object);
		}

		// The others of the formation as well, even if they have no life time
		std::set<uint> objects;
		for (const auto& [object, lifeTime] : global->lifeTimes)
		{
			if (!Exists(object) || disappearing.contains(object) || disappearing.contains(lifeTime.leader))
				objects.insert(object);
		}
		for (const auto& mission : global->missions)
		{
			for (const auto& object : std::views::values(mission.objects))
			{
				if (disappearing.contains(object.id) || disappearing.contains(object.leader))
					objects.insert(object.id);
			}
		}
		for (const uint object : objects)
		{
			global->lifeTimes.erase(object);
			if (Exists(object))
				pub::SpaceObj::Destroy(object, DestroyType::VANISH);
		}
	}
} // namespace Plugins::Missions
