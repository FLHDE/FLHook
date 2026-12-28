#include "Missions.hpp"

/** @brief Who and what is in a mission. */
namespace Plugins::Missions
{
	const uint ACTIVATOR = CreateID("activator");
	const uint STRANGER = CreateID("stranger");
	const uint ANYBODY = CreateID("any");
	const uint ALL = CreateID("all");

	/** @brief Finds the ship of a player, or the object itself. */
	uint GetSpaceId(const Member& member)
	{
		uint object = member.id;
		if (member.isPlayer)
		{
			object = 0;
			if (IsPlaying(member.id))
				pub::Player::GetShip(member.id, object);
		}
		return Exists(object) ? object : 0;
	}

	/** @brief Checks whether a player is online and has selected a character. */
	bool IsPlaying(ClientId client)
	{
		return Hk::Client::IsValidClientID(client) && !Hk::Client::IsInCharSelectMenu(client);
	}

	/** @brief Finds who has a name or a label. */
	std::vector<Member> FindMembers(const Mission& mission, uint name, const Member& activator)
	{
		std::vector<Member> members;
		if (!name)
			return members;
		if (name == ACTIVATOR)
		{
			if (activator.id)
				members.push_back(activator);
		}
		else if (name == STRANGER)
		{
			for (uint client = 1; client <= MAX_CLIENT_ID; client++)
			{
				if (IsPlaying(client) && !mission.players.contains(client))
					members.push_back({true, client});
			}
		}
		else if (name == ANYBODY)
		{
			for (const auto& client : std::views::keys(mission.players))
				members.push_back({true, client});
		}
		else if (const auto object = mission.objects.find(name); object != mission.objects.end())
			members.push_back({false, object->second.id});
		else if (const auto label = mission.labels.find(name); label != mission.labels.end())
			members = label->second;
		else if (Exists(name)) // The ID of a solar of the game is the one of its nickname
			members.push_back({false, name});
		return members;
	}

	/** @brief Checks whether a name or a label means somebody. */
	bool IsMeant(const Mission& mission, uint name, const Member& member)
	{
		if (!member.id)
			return false;
		if (name == STRANGER)
			return member.isPlayer && !mission.players.contains(member.id);
		if (name == ANYBODY)
			return member.isPlayer && mission.players.contains(member.id);
		if (const auto object = mission.objects.find(name); object != mission.objects.end())
			return member == Member {false, object->second.id};
		if (const auto label = mission.labels.find(name); label != mission.labels.end())
			return std::ranges::find(label->second, member) != label->second.end();
		return member == Member {false, name};
	}

	/** @brief Finds an object by its name, or the ship of the first player with a label. */
	uint FindObject(const Mission& mission, uint name)
	{
		for (const auto& member : FindMembers(mission, name))
		{
			if (const uint object = GetSpaceId(member))
				return object;
		}
		return 0;
	}

	/** @brief Finds items in the cargo hold of a player. */
	std::vector<CargoInfo> FindCargo(ClientId client, uint good)
	{
		int space = 0;
		std::vector<CargoInfo> found;
		if (const auto cargo = Hk::Player::EnumCargo(client, space); cargo.has_value())
			std::ranges::copy_if(cargo.value(), std::back_inserter(found), [good](const auto& item) { return item.archId == good && !item.isMounted; });
		return found;
	}

	/** @brief Finds something that a mission has created. */
	std::pair<const uint, SpaceObject>* FindCreatedObject(Mission& mission, uint id)
	{
		const auto found = std::ranges::find_if(mission.objects, [id](const auto& entry) { return entry.second.id == id; });
		return found != mission.objects.end() ? &*found : nullptr;
	}

	/** @brief Gives a label to somebody. */
	void AddLabel(Mission& mission, const Member& member, uint label)
	{
		if (!label || !member.id || (member.isPlayer && !IsPlaying(member.id)))
			return;
		if (member.isPlayer)
			mission.players.try_emplace(member.id);
		auto& members = mission.labels[label];
		if (std::ranges::find(members, member) == members.end())
			members.push_back(member);
	}

	/**
	 * @brief Takes a label from somebody, and nothing else.
	 * @param mission The mission.
	 * @param member The player or the object.
	 * @param label The label.
	 * @return True if they had it.
	 */
	static bool TakeLabel(Mission& mission, const Member& member, uint label)
	{
		const auto members = mission.labels.find(label);
		if (members == mission.labels.end() || std::erase(members->second, member) == 0)
			return false;
		if (members->second.empty())
			mission.labels.erase(members);
		return true;
	}

	/**
	 * @brief Finds the labels of somebody.
	 * @param mission The mission.
	 * @param member The player or the object.
	 * @return The labels.
	 */
	static std::vector<uint> GetLabels(const Mission& mission, const Member& member)
	{
		std::vector<uint> labels;
		for (const auto& [label, members] : mission.labels)
		{
			if (std::ranges::find(members, member) != members.end())
				labels.push_back(label);
		}
		return labels;
	}

	/**
	 * @brief Takes everything from a player that a mission has given to them.
	 * @param mission The mission.
	 * @param client The player.
	 * @param participant What they have got.
	 */
	static void CleanUp(const Mission& mission, ClientId client, const Participant& participant)
	{
		for (const auto object : participant.marks)
			Hk::Player::MarkObj(client, object, 0);
		if (participant.objective)
			ClearObjective(mission, client);
		if (participant.hasMusic)
		{
			pub::Audio::Tryptich music {};
			pub::Audio::SetMusic(client, music);
		}

		uint current = 0;
		pub::Player::GetMsnID(client, current);
		if (current == mission.id)
			pub::Player::SetMsnID(client, 0, 0, false, 0);

		int space = 0;
		if (const auto cargo = Hk::Player::EnumCargo(client, space); cargo.has_value())
		{
			for (const auto& item : cargo.value())
			{
				if (item.isMission)
					Hk::Player::RemoveCargo(client, static_cast<ushort>(item.id), item.count);
			}
		}
	}

	/** @brief Lets a player leave the mission. */
	void RemovePlayer(Mission& mission, ClientId client)
	{
		const auto player = mission.players.find(client);
		if (player == mission.players.end())
			return;

		const Member member {true, client};
		Event event {.type = EventType::LeaveMission, .who = member, .mission = mission.id, .others = GetLabels(mission, member)};
		for (const uint label : event.others)
			TakeLabel(mission, member, label);
		const Participant participant = std::move(player->second);
		mission.players.erase(player);
		mission.popUps.erase(client);
		if (IsPlaying(client))
			CleanUp(mission, client, participant);
		Raise(std::move(event));
	}

	/** @brief Takes a label from somebody. */
	void RemoveLabel(Mission& mission, const Member& member, uint label)
	{
		if (!member.isPlayer)
		{
			TakeLabel(mission, member, label);
			return;
		}

		// The player still has the label for the condition that waits for somebody to leave
		const auto labels = GetLabels(mission, member);
		if (labels.size() == 1 && labels[0] == label)
			RemovePlayer(mission, member.id);
		else
			TakeLabel(mission, member, label);
	}

	/** @brief Lets a mission forget an object that does not exist any more. */
	void RemoveObject(Mission& mission, uint object)
	{
		const Member member {false, object};
		for (const uint label : GetLabels(mission, member))
			TakeLabel(mission, member, label);
		std::erase_if(mission.objects, [object](const auto& entry) { return entry.second.id == object; });
		for (auto& participant : std::views::values(mission.players))
			participant.marks.erase(object);
	}
} // namespace Plugins::Missions
