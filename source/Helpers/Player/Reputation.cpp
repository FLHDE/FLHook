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

		int iPlayerRep = 0;
		pub::Player::GetRep(client, iPlayerRep);
		while (ini.read_value())
		{
			if (ini.is_value("house"))
			{
				float fRep = ini.get_value_float(0);
				const char* szRepGroupName = ini.get_value_string(1);

				uint iRepGroupId = 0;
				pub::Reputation::GetReputationGroup(iRepGroupId, szRepGroupName);
				pub::Reputation::SetReputation(iPlayerRep, iRepGroupId, fRep);
			}
		}

		ini.close();
		return {};
	}

	cpp::result<void, Error> SetRep(const std::variant<uint, std::wstring>& player, const std::wstring& wscRepGroup, float fValue)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint iRepGroupId = 0;
		pub::Reputation::GetReputationGroup(iRepGroupId, wstos(wscRepGroup).c_str());
		if (iRepGroupId == -1)
			return cpp::fail(Error::InvalidRepGroup);

		int iPlayerRep = 0;
		pub::Player::GetRep(client, iPlayerRep);
		pub::Reputation::SetReputation(iPlayerRep, iRepGroupId, fValue);
		return {};
	}

	cpp::result<float, Error> GetRep(const std::variant<uint, std::wstring>& player, const std::variant<uint, std::wstring>& repGroup)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint repGroupId = 0;
		if (repGroup.index() == 1)
		{
			pub::Reputation::GetReputationGroup(repGroupId, wstos(std::get<std::wstring>(repGroup)).c_str());
			if (repGroupId == UINT_MAX)
				return cpp::fail(Error::InvalidRepGroup);
		}
		else
		{
			repGroupId = std::get<uint>(repGroup);
		}

		int playerRep = 0;
		pub::Player::GetRep(client, playerRep);
		float playerFactionRep = 0;
		pub::Reputation::GetGroupFeelingsTowards(playerRep, repGroupId, playerFactionRep);
		return playerFactionRep;
	}

	/// Get the nickname of the faction that the player is affiliated with, e.g. li_n_grp.
	cpp::result<std::wstring, Error> GetAffiliation(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		int playerRep = 0;
		pub::Player::GetRep(client, playerRep);

		// pub::Reputation::GetAffiliation does the same for NPCs, but never returns a faction for players.
		uint affiliation = 0;
		TString<16> nickname;
		if (Reputation::Vibe::GetAffiliation(playerRep, affiliation, false) != 0 || Reputation::get_nickname(nickname, affiliation) != 0)
			return cpp::fail(Error::InvalidRepGroup);

		return stows(nickname.data);
	}
} // namespace Hk::Player
