#include "Actions.hpp"

/** @brief What triggers can do with the credits, the cargo, the reputation and the ships of players. */
namespace Plugins::Missions
{
	/**
	 * @brief Reads Act_AddCargo.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadAddCargo(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint good = ReadId(values, "good", [](uint id) { return GoodList::find_by_id(id) && Archetype::GetEquipment(id); });
		const int count = values.ReadInteger();
		const bool isMission = values.ReadFlag();
		if (count <= 0)
			values.AddMistake("the number of items has to be 1 or more.");
		return ForPlayers(label, [=](const Mission&, ClientId client) {
			float space = 0;
			pub::Player::GetRemainingHoldSize(client, space);
			if (space >= Archetype::GetEquipment(good)->fVolume * static_cast<float>(count))
				Hk::Player::AddCargo(client, good, count, isMission);
		});
	}

	/**
	 * @brief Reads Act_RemoveCargo.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadRemoveCargo(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint good = ReadId(values, "good", [](uint id) { return GoodList::find_by_id(id); });
		const int count = values.ReadInteger();
		return ForPlayers(label, [=](const Mission&, ClientId client) {
			int left = count;
			for (const auto& item : FindCargo(client, good))
			{
				const int part = std::min(left, item.count);
				if (part <= 0)
					break;
				Hk::Player::RemoveCargo(client, static_cast<ushort>(item.id), part);
				left -= part;
			}
		});
	}

	/**
	 * @brief Changes the money of a player, but not beyond what is possible.
	 * @param client The player.
	 * @param amount How much they get. It can be negative.
	 */
	static void ChangeCash(ClientId client, int64 amount)
	{
		int cash = 0;
		pub::Player::InspectCash(client, cash);
		pub::Player::AdjustCash(client, static_cast<int>(std::clamp<int64>(cash + amount, 0, std::numeric_limits<int>::max()) - cash));
	}

	/**
	 * @brief Reads Act_AdjAcct.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadAdjAcct(Values& values)
	{
		const uint label = values.ReadName("the label");
		const int amount = values.ReadInteger();
		const bool isShared = values.ReadFlag();
		return [=](Mission& mission, const Member& activator) {
			const auto members = FindMembers(mission, label, activator);
			const auto players = std::ranges::count_if(members, [](const Member& member) { return member.isPlayer && IsPlaying(member.id); });
			const int share = isShared && players > 0 ? amount / static_cast<int>(players) : amount;
			ForPlayers(label, [share](const Mission&, ClientId client) { ChangeCash(client, share); })(mission, activator);
		};
	}

	/**
	 * @brief Reads Act_AdjRep.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadAdjRep(Values& values)
	{
		const uint label = values.ReadName("the label");
		const std::string faction = values.ReadText();
		values.Check(FindFaction(faction).has_value(), "faction", faction);

		const float change = values.IsNumberNext() ? values.ReadNumber()
		                                           : GetReputationChange(faction,
		                                                 values.ReadOneOf<std::string>({{"objectdestruction", "object_destruction"},
		                                                                                   {"missionsuccess", "random_mission_success"},
		                                                                                   {"missionfailure", "random_mission_failure"},
		                                                                                   {"missionabortion", "random_mission_abortion"}},
		                                                     "object_destruction"));
		return ForPlayers(label, [faction, change](const Mission&, ClientId client) { ChangeReputation(client, faction, change); });
	}

	/**
	 * @brief Reads Act_SetShipAndLoadout.
	 * @param values The values.
	 * @return The action.
	 */
	static Action ReadSetShipAndLoadout(Values& values)
	{
		const uint label = values.ReadName("the label");
		const uint ship = ReadId(values, "ship", [](uint id) { return Archetype::GetShip(id); });
		EquipDescVector loadout;
		ReadId(values, "loadout", [&loadout](uint id) { return pub::GetLoadout(loadout, id) == 0 && !loadout.equip.empty(); });
		return ForPlayers(label, [ship, loadout](const Mission&, ClientId client) { Hk::Player::SetShip(client, ship, loadout); });
	}

	/**
	 * @brief Lets a player leave their group.
	 * @param client The player.
	 */
	static void LeaveGroup(const Mission&, ClientId client)
	{
		if (auto* group = CPlayerGroup::FromGroupID(Players.GetGroupID(client)))
			group->DelMember(client);
	}

	/** @brief The actions for what players own. */
	const ActionReaders& GetPlayerActions()
	{
		static const ActionReaders readers = {
		    {"addcargo", ReadAddCargo},
		    {"removecargo", ReadRemoveCargo},
		    {"adjacct", ReadAdjAcct},
		    {"adjrep", ReadAdjRep},
		    {"setshipandloadout", ReadSetShipAndLoadout},
		    {"leavegroup", [](Values& all) { return ForPlayers(all.ReadName("the label"), LeaveGroup); }},
		};
		return readers;
	}
} // namespace Plugins::Missions
