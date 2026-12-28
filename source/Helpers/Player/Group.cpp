#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Adds a player to a group. */
	cpp::result<void, Error> AddToGroup(ClientId client, uint groupId)
	{
		if (!Client::IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		if (const uint currentGroupId = Players.GetGroupID(client); currentGroupId == groupId)
			return cpp::fail(Error::InvalidGroupId);

		CPlayerGroup* group = CPlayerGroup::FromGroupID(groupId);
		if (!group)
			return cpp::fail(Error::InvalidGroupId);

		group->AddMember(client);
		return {};
	}

	/** @brief Finds the group of a player. */
	cpp::result<const uint, Error> GetGroupID(ClientId client)
	{
		if (!Client::IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		return Players.GetGroupID(client);
	}

	/** @brief Finds everyone who is in the group of a player. */
	cpp::result<std::vector<GroupMember>, Error> GetGroupMembers(const PlayerRef& player)
	{
		std::vector<GroupMember> members;
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		st6::vector<uint> memberIds;
		pub::Player::GetGroupMembers(client, memberIds);

		for (uint i : memberIds)
		{
			GroupMember member = {i, ToWChar(Players.GetActiveCharacterName(i))};
			members.push_back(member);
		}

		return members;
	}
} // namespace Hk::Player
