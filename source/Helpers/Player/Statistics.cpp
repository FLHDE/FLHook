#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Finds the rank of a player. */
	cpp::result<int, Error> GetRank(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);

		// This is the rank that the server writes to the save file. pub::Player::GetRank returns a different one.
		uint rank = 0;
		if (Hk::Client::IsInCharSelectMenu(client) || Reputation::Vibe::GetRank(playerReputation, rank) != 0)
			return cpp::fail(Error::CharacterNotSelected);

		return static_cast<int>(rank);
	}

	/** @brief Finds how long a character has been played. */
	cpp::result<int, Error> GetOnlineTime(const PlayerRef& player)
	{
		const auto file = ReadCharacter(player);
		if (file.has_error())
			return cpp::fail(file.error());
		return ToInt(ToWide(file.value().Get("total_time_played", "mplayer")));
	}

	/** @brief Counts how many players a player has killed. */
	cpp::result<int, Error> GetPvpKills(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);
		int kills = 0;
		pub::Player::GetNumKills(client, kills);
		return kills;
	}

	/** @brief Sets how many players a player has killed. */
	cpp::result<void, Error> SetPvpKills(const PlayerRef& player, int killAmount)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		pub::Player::SetNumKills(client, killAmount);

		return {};
	}

	/** @brief Adds one to the players that a player has killed. */
	cpp::result<int, Error> IncrementPvpKills(const PlayerRef& player)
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
