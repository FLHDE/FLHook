#include "Missions.hpp"

/** @brief Shows players the way. */
namespace Plugins::Missions
{
	/**
	 * @brief Finds the object in space that belongs to a base.
	 * @param base The base.
	 * @return The object, or 0 if there is none.
	 */
	static uint GetObjectOfBase(uint base)
	{
		const auto* info = Universe::get_base(base);
		return info && Exists(info->lSpaceObjId) ? info->lSpaceObjId : 0;
	}

	/**
	 * @brief Finds where a player is. On a base, this is the place of the base.
	 * @param client The player.
	 * @return The place, or nothing if it is not known.
	 */
	static std::optional<Waypoint> FindPlayer(ClientId client)
	{
		uint base = 0;
		pub::Player::GetBase(client, base);
		Waypoint place;
		place.object = base ? GetObjectOfBase(base) : GetSpaceId({true, client});
		Matrix rotation {};
		if (!place.object || pub::SpaceObj::GetLocation(place.object, place.position, rotation) != 0)
			return std::nullopt;
		pub::SpaceObj::GetSystem(place.object, place.system);
		return place;
	}

	/** @brief Sets the waypoints of a player, like the player can do it on the map. */
	void SetWaypoints(const Mission& mission, ClientId client, const Objective& target)
	{
		const auto player = mission.players.find(client);
		if (player != mission.players.end() && player->second.objective)
			return;
		if (target.text)
			pub::Player::DisplayMissionMessage(client, CreateText(target.text), MissionMessageType_Type1, true);

		const Waypoint end {target.position, target.object, target.system};
		if (!target.system || !target.usesRoute)
		{
			BestPathInfo path {.reputation = Players[client].iReputation, .count = target.system ? 1u : 0u, .waypoints = {end}};
			const size_t size = offsetof(BestPathInfo, waypoints) + path.count * sizeof(Waypoint);
			pub::Player::ReturnBestPath(client, reinterpret_cast<uchar*>(&path), static_cast<int>(size));
		}
		else if (const auto start = FindPlayer(client))
			Hk::Player::SendBestPath(client, start->system, start->position, end.system, end.position);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////
	// Objectives
	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/**
	 * @brief Creates a part of the way to an objective.
	 * @param type What is shown of it.
	 * @param text The text.
	 * @param place The place.
	 * @return The part.
	 */
	static pub::Player::MissionObjective CreatePart(uint type, FmtStr text, const Waypoint& place)
	{
		FmtStr::NavMarker marker;
		marker.system = place.system;
		marker.position = place.position;
		text.append_nav_marker(marker);
		if (place.object)
			text.append_rep_instance(static_cast<int>(place.object));
		return {type, text};
	}

	/**
	 * @brief Finds the system on the other side of a jump gate or jump hole.
	 * @param object The object.
	 * @return The system, or 0 if it is something else.
	 */
	static uint FindSystemBehind(uint object)
	{
		uint type = 0;
		pub::SpaceObj::GetType(object, type);
		if (!(type & (OBJ_JUMP_GATE | OBJ_JUMP_HOLE)))
			return 0;
		const auto* solar = static_cast<const CSolar*>(::FindObject(object));
		return solar ? solar->get_dest_system() : 0;
	}

	/**
	 * @brief Finds the way from a player to their objective, up to where they leave the system.
	 * @param client The player.
	 * @param objective The objective.
	 * @return The waypoints. The last one is the target, or the jump gate to the next system. There are none if the player is on the way to another system.
	 */
	static std::vector<Waypoint> FindWay(ClientId client, const Objective& objective)
	{
		const auto start = FindPlayer(client);
		if (!start || !objective.system)
			return {};

		Waypoint end {objective.position, objective.object, objective.system};
		const uint jump = start->system == objective.system ? 0 : Hk::Solar::FindNextJump(start->system, objective.system);
		if (jump)
		{
			Matrix rotation {};
			end = {.object = jump, .system = start->system};
			pub::SpaceObj::GetLocation(jump, end.position, rotation);
		}
		if (end.system != start->system || (!jump && !objective.usesRoute))
			return {end};

		auto way = Hk::Player::FindBestPath(client, *start, end).value();
		if (way.empty())
			return {end};
		way.back().object = end.object; // the game leaves it out
		return way;
	}

	/**
	 * @brief Checks whether two ways are the same.
	 * @param first One of them.
	 * @param second The other one.
	 * @return True if a player would see no difference.
	 */
	static bool IsSameWay(const std::vector<Waypoint>& first, const std::vector<Waypoint>& second)
	{
		return std::ranges::equal(first, second, [](const Waypoint& one, const Waypoint& other) {
			return one.object == other.object && one.system == other.system && Hk::Math::Distance3D(one.position, other.position) < 1;
		});
	}

	/**
	 * @brief Writes what a player has to do at the first waypoint, if it is a trade lane, a jump gate or a jump hole.
	 * @param way The waypoints.
	 * @return The text, or nothing if the player only has to fly there.
	 */
	static std::optional<FmtStr> CreateInstruction(const std::vector<Waypoint>& way)
	{
		constexpr uint LANE_TEXT = 13060;
		constexpr uint LANE_TO_JUMP_TEXT = 13071;
		constexpr uint JUMP_TEXT = 13080;
		if (way.empty())
			return std::nullopt;

		uint type = 0;
		pub::SpaceObj::GetType(way.front().object, type);
		const bool isLane = type & OBJ_TRADELANE_RING;
		if (!isLane && way.size() > 1)
			return std::nullopt;
		const uint nextSystem = FindSystemBehind(way.back().object);
		if (!nextSystem)
			return isLane ? std::optional(FmtStr(LANE_TEXT, nullptr)) : std::nullopt;
		FmtStr text(isLane ? LANE_TO_JUMP_TEXT : JUMP_TEXT, nullptr);
		text.append_system(nextSystem);
		return text;
	}

	/**
	 * @brief Creates what a player sees of the way to their objective.
	 * @param client The player.
	 * @param objective The objective.
	 * @param way The waypoints, see FindWay.
	 * @return The parts of the way.
	 */
	static std::vector<pub::Player::MissionObjective> CreateParts(ClientId client, const Objective& objective, const std::vector<Waypoint>& way)
	{
		using enum pub::Player::MissionObjectiveType;
		constexpr uint LAUNCH_TEXT = 13081;
		if (!objective.system)
			return {{MissionText | SimpleEntry | ActiveLog, CreateText(objective.text)}};

		// Only the first text appears in the middle of the screen, and none while a trade lane carries the player
		const bool isInTradelane = ClientInfo[client].isInTradelane;
		uint firstText = isInTradelane ? 0 : MissionText;

		std::vector<pub::Player::MissionObjective> parts;
		uint base = 0;
		pub::Player::GetBase(client, base);
		if (const auto start = FindPlayer(client); base && start)
		{
			FmtStr text(LAUNCH_TEXT, nullptr);
			text.append_base(base);
			parts.push_back(CreatePart(std::exchange(firstText, 0), text, *start));
		}
		const auto instruction = isInTradelane ? std::nullopt : CreateInstruction(way);
		if (instruction)
			parts.push_back(CreatePart(ObjectiveWaypoint | std::exchange(firstText, 0), *instruction, way.front()));

		// Without another waypoint before the last one, the game doesn't draw the lines on the map correctly, and the target can't be selected
		for (const auto& waypoint : way | std::views::drop(instruction ? 1 : 0))
			parts.push_back(CreatePart(IntermediateWaypoint, FmtStr(1, nullptr), waypoint));
		const Waypoint end {objective.position, objective.object, objective.system};
		parts.push_back(CreatePart(ObjectiveWaypoint | ActiveLog | firstText, CreateText(objective.text), end));
		return parts;
	}

	/**
	 * @brief Sends a player their objective.
	 * @param mission The mission.
	 * @param client The player.
	 * @param participant What the mission knows about the player.
	 */
	static void SendObjective(const Mission& mission, ClientId client, const Participant& participant)
	{
		constexpr uint DESCRIPTION = 327681; // "%F0 %F1"
		constexpr uint REWARD = 327682;
		const Offer& offer = mission.definition->offer;
		FmtStr reward(REWARD, nullptr);
		reward.append_int(offer.reward);
		FmtStr description(DESCRIPTION, nullptr);
		description.append_fmt_str(reward);
		description.append_fmt_str(CreateText(offer.description));

		const auto parts = CreateParts(client, *participant.objective, participant.way);
		pub::Player::SetMissionObjectives(client, mission.id, parts.data(), parts.size(), CreateText(offer.title), 0, description);
	}

	/** @brief Shows a player what to do and where to fly to. */
	void SetObjective(Mission& mission, ClientId client, const Objective& objective)
	{
		const auto player = mission.players.find(client);
		if (player == mission.players.end())
			return;
		player->second.objective = objective;
		player->second.way = FindWay(client, objective);
		pub::Player::GetBase(client, player->second.base);
		SendObjective(mission, client, player->second);
	}

	/** @brief Takes the objective from a player. */
	void ClearObjective(const Mission& mission, ClientId client)
	{
		pub::Player::SetMissionObjectives(client, mission.id, nullptr, 0, FmtStr(1, nullptr), 0, FmtStr(1, nullptr));
	}

	/** @brief Shows players the way again if it has changed, for example because they have flown somewhere else or have got to another system. */
	void UpdateObjectives(Mission& mission)
	{
		constexpr mstime INTERVAL = 1000;
		const mstime now = GetNow();
		for (auto& [client, participant] : mission.players)
		{
			if (!participant.objective || !IsPlaying(client) || ClientInfo[client].isInTradelane || now - participant.lastUpdate < INTERVAL)
				continue;
			participant.lastUpdate = now;

			// On the way to another system, the player is neither in space nor on a base
			uint base = 0;
			pub::Player::GetBase(client, base);
			if (!base && !GetSpaceId({true, client}))
				continue;
			auto way = FindWay(client, *participant.objective);
			if (base == participant.base && IsSameWay(way, participant.way))
				continue;
			participant.base = base;
			participant.way = std::move(way);
			SendObjective(mission, client, participant);
		}
	}

	/** @brief Called when a player enters a trade lane. */
	void EnterTradelane(Mission& mission, ClientId client, uint ring)
	{
		const auto player = mission.players.find(client);
		if (player == mission.players.end())
			return;
		auto& way = player->second.way;
		if (way.size() < 2 || way.front().object != ring)
			return;
		way.erase(way.begin());
		SendObjective(mission, client, player->second);
	}
} // namespace Plugins::Missions
