#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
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

	cpp::result<const uint, Error> GetGroupID(ClientId client)
	{
		if (!Client::IsValidClientID(client))
			return cpp::fail(Error::InvalidClientId);

		return Players.GetGroupID(client);
	}

	cpp::result<std::vector<GroupMember>, Error> GetGroupMembers(const std::variant<uint, std::wstring>& player)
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
