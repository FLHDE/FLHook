#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	cpp::result<int, Error> GetRank(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		int playerRep = 0;
		pub::Player::GetRep(client, playerRep);

		// This is the rank that the server writes to the save file. pub::Player::GetRank returns a different one.
		uint rank = 0;
		if (Hk::Client::IsInCharSelectMenu(client) || Reputation::Vibe::GetRank(playerRep, rank) != 0)
			return cpp::fail(Error::CharacterNotSelected);

		return static_cast<int>(rank);
	}

	/// Get online time.
	cpp::result<int, Error> GetOnlineTime(const std::variant<uint, std::wstring>& player)
	{
		return ReadFromCharFile(player, [](const std::string& file) { return IniGetI(file, "mPlayer", "total_time_played", 0); });
	}

	cpp::result<int, Error> GetPvpKills(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);
		int kills = 0;
		pub::Player::GetNumKills(client, kills);
		return kills;
	}

	cpp::result<void, Error> SetPvpKills(const std::variant<uint, std::wstring>& player, int killAmount)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		pub::Player::SetNumKills(client, killAmount);

		return {};
	}

	cpp::result<int, Error> IncrementPvpKills(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		int kills = 0;
		pub::Player::GetNumKills(client, kills);
		kills++;
		pub::Player::SetNumKills(client, kills);

		return kills;
	}
} // namespace Hk::Player
