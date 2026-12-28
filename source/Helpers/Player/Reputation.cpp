#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	cpp::result<void, Error> ResetRep(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		INI_Reader ini;
		if (!ini.open("mpnewcharacter.fl", false))
			return cpp::fail(Error::MpNewCharacterFileNotFoundOrInvalid);

		ini.read_header();
		if (!ini.is_header("Player"))
		{
			ini.close();
			return cpp::fail(Error::MpNewCharacterFileNotFoundOrInvalid);
		}

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);
		while (ini.read_value())
		{
			if (ini.is_value("house"))
			{
				float reputation = ini.get_value_float(0);
				const char* repGroupName = ini.get_value_string(1);

				uint repGroupId = 0;
				pub::Reputation::GetReputationGroup(repGroupId, repGroupName);
				pub::Reputation::SetReputation(playerReputation, repGroupId, reputation);
			}
		}

		ini.close();
		return {};
	}

	cpp::result<void, Error> SetRep(const std::variant<uint, std::wstring>& player, const std::wstring& repGroup, float value)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint repGroupId = 0;
		pub::Reputation::GetReputationGroup(repGroupId, ToNarrow(repGroup).c_str());
		if (repGroupId == -1)
			return cpp::fail(Error::InvalidRepGroup);

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);
		pub::Reputation::SetReputation(playerReputation, repGroupId, value);
		return {};
	}

	cpp::result<float, Error> GetRep(const std::variant<uint, std::wstring>& player, const std::variant<uint, std::wstring>& repGroup)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint repGroupId = 0;
		if (repGroup.index() == 1)
		{
			pub::Reputation::GetReputationGroup(repGroupId, ToNarrow(std::get<std::wstring>(repGroup)).c_str());
			if (repGroupId == UINT_MAX)
				return cpp::fail(Error::InvalidRepGroup);
		}
		else
		{
			repGroupId = std::get<uint>(repGroup);
		}

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);
		float playerFactionReputation = 0;
		pub::Reputation::GetGroupFeelingsTowards(playerReputation, repGroupId, playerFactionReputation);
		return playerFactionReputation;
	}

	cpp::result<std::wstring, Error> GetAffiliation(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);

		// pub::Reputation::GetAffiliation does the same for NPCs, but never returns a faction for players.
		uint affiliation = 0;
		TString<16> nickname;
		if (Reputation::Vibe::GetAffiliation(playerReputation, affiliation, false) != 0 || Reputation::get_nickname(nickname, affiliation) != 0)
			return cpp::fail(Error::InvalidRepGroup);

		return ToWide(nickname.data);
	}
} // namespace Hk::Player
