#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Sets the reputation of a player to that of a new character. */
	cpp::result<void, Error> ResetRep(const PlayerRef& player)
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

	/** @brief Sets what a faction thinks of a player. */
	cpp::result<void, Error> SetRep(const PlayerRef& player, const std::wstring& repGroup, float value)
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

	/** @brief Finds what a faction thinks of a player. */
	cpp::result<float, Error> GetRep(const PlayerRef& player, const IdOrName& repGroup)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint repGroupId = 0;
		if (std::holds_alternative<std::wstring>(repGroup))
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

	/** @brief Finds the faction that a player belongs to. */
	cpp::result<std::wstring, Error> GetAffiliation(const PlayerRef& player)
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
