#include "Missions.hpp"

/** @brief Shows players the way. */
namespace Plugins::Missions
{
	/** @brief A place in the packets about waypoints. */
	struct Waypoint final
	{
		Vector position {};
		uint object = 0;
		uint system = 0;
	};

	/** @brief The packet about waypoints. Its size depends on how many there are. */
	struct WaypointPacket final
	{
		int reputation = 0;
		uint count = 0;
		bool isImpossible = false;
		std::array<Waypoint, 2> waypoints;

		/**
		 * @brief Calculates how much of it has to be sent.
		 * @return The size in bytes.
		 */
		int GetSize() const { return static_cast<int>(offsetof(WaypointPacket, waypoints) + count * sizeof(Waypoint)); }
	};
	static_assert(sizeof(WaypointPacket) == 52);

	FmtStr CreateText(uint text)
	{
		FmtStr message(text, nullptr);
		message.begin_mad_lib(text);
		message.end_mad_lib();
		return message;
	}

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
		Matrix rotation;
		if (!place.object || pub::SpaceObj::GetLocation(place.object, place.position, rotation) != 0)
			return std::nullopt;
		pub::SpaceObj::GetSystem(place.object, place.system);
		return place;
	}

	void SetWaypoints(const Mission& mission, ClientId client, const Objective& target)
	{
		const auto player = mission.players.find(client);
		if (player != mission.players.end() && player->second.objective)
			return;
		if (target.text)
			pub::Player::DisplayMissionMessage(client, CreateText(target.text), MissionMessageType_Type1, true);

		WaypointPacket packet;
		packet.reputation = Players[client].iReputation;
		const Waypoint end {target.position, target.object, target.system};
		if (!target.system)
			pub::Player::ReturnBestPath(client, reinterpret_cast<uchar*>(&packet), packet.GetSize());
		else if (!target.usesRoute)
		{
			packet.count = 1;
			packet.waypoints[0] = end;
			pub::Player::ReturnBestPath(client, reinterpret_cast<uchar*>(&packet), packet.GetSize());
		}
		else if (const auto start = FindPlayer(client))
		{
			packet.count = 2;
			packet.waypoints = {*start, end};
			Server.RequestBestPath(client, reinterpret_cast<uchar*>(&packet), packet.GetSize());
		}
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
	 * @brief Finds where a player has to fly to next.
	 * @param client The player.
	 * @param objective Where they should get to in the end.
	 * @return The jump gate to the next system, the target system if they are there already or if there is no way, or 0 if there is no place.
	 */
	static uint FindNextPlace(ClientId client, const Objective& objective)
	{
		uint system = 0;
		pub::Player::GetSystem(client, system);
		if (!objective.system || system == objective.system)
			return objective.system;
		const uint jump = Hk::Solar::FindNextJump(system, objective.system);
		return jump ? jump : objective.system;
	}

	/**
	 * @brief Creates the way from a player to their objective.
	 * @param client The player.
	 * @param objective The objective.
	 * @param nextPlace Where the player has to fly to next, see FindNextPlace.
	 * @return The parts of the way.
	 */
	static std::vector<pub::Player::MissionObjective> CreateWay(ClientId client, const Objective& objective, uint nextPlace)
	{
		using enum pub::Player::MissionObjectiveType;
		constexpr uint LAUNCH_TEXT = 13081;
		constexpr uint JUMP_TEXT = 13080;
		if (!objective.system)
			return {{MissionText | SimpleEntry | ActiveLog, CreateText(objective.text)}};

		std::vector<pub::Player::MissionObjective> way;
		uint base = 0;
		pub::Player::GetBase(client, base);
		const auto start = FindPlayer(client);
		if (base && start)
		{
			FmtStr text(LAUNCH_TEXT, nullptr);
			text.append_base(base);
			way.push_back(CreatePart(MissionText, text, *start));
		}
		if (nextPlace != objective.system)
		{
			Waypoint jump {.object = nextPlace};
			Matrix rotation;
			uint nextSystem = 0;
			pub::SpaceObj::GetLocation(nextPlace, jump.position, rotation);
			pub::SpaceObj::GetSystem(nextPlace, jump.system);
			if (const auto* solar = static_cast<const CSolar*>(::FindObject(nextPlace)))
				nextSystem = solar->get_dest_system();
			FmtStr text(JUMP_TEXT, nullptr);
			text.append_system(nextSystem);
			way.push_back(CreatePart(way.empty() ? ObjectiveWaypoint | MissionText : ObjectiveWaypoint, text, jump));
		}

		// Without another waypoint before the last one, the game doesn't draw the lines on the map correctly, and the target can't be selected
		const Waypoint end {objective.position, objective.object, objective.system};
		const uint lastType = ObjectiveWaypoint | ActiveLog | (way.empty() ? MissionText : SimpleEntry);
		way.push_back(CreatePart(IntermediateWaypoint, FmtStr(1, nullptr), end));
		way.push_back(CreatePart(lastType, CreateText(objective.text), end));
		return way;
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

		const auto way = CreateWay(client, *participant.objective, participant.nextPlace);
		pub::Player::SetMissionObjectives(client, mission.id, way.data(), way.size(), CreateText(offer.title), 0, description);
	}

	void SetObjective(Mission& mission, ClientId client, const Objective& objective)
	{
		const auto player = mission.players.find(client);
		if (player == mission.players.end())
			return;
		player->second.objective = objective;
		player->second.nextPlace = FindNextPlace(client, objective);
		SendObjective(mission, client, player->second);
	}

	void ClearObjective(const Mission& mission, ClientId client)
	{
		pub::Player::SetMissionObjectives(client, mission.id, nullptr, 0, FmtStr(1, nullptr), 0, FmtStr(1, nullptr));
	}

	void UpdateObjectives(Mission& mission)
	{
		for (auto& [client, participant] : mission.players)
		{
			if (!participant.objective || !IsPlaying(client))
				continue;

			// On the way to another system, the player is neither in space nor on a base
			uint base = 0;
			pub::Player::GetBase(client, base);
			if (!base && !GetSpaceId({true, client}))
				continue;
			const uint nextPlace = FindNextPlace(client, *participant.objective);
			if (std::exchange(participant.nextPlace, nextPlace) != nextPlace)
				SendObjective(mission, client, participant);
		}
	}
} // namespace Plugins::Missions
