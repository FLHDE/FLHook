#include "Helpers/Player/CharacterEditor.hpp"
#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Sets the reputation of a player to that of a new character. */
	cpp::result<void, Error> ResetRep(const PlayerRef& player)
	{
		const auto reputations = CharacterEditor::GetFirstReputation();
		if (reputations.empty())
			return cpp::fail(Error::MpNewCharacterFileNotFoundOrInvalid);

		ClientId client = Hk::Client::ExtractClientID(player);
		if (client == UINT_MAX)
		{
			return CharacterEditor::Change(player, [&reputations](CharacterDetails& details) {
				for (const auto& [faction, value] : reputations)
					details.reputation[faction] = value;
			});
		}

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);
		for (const auto& [faction, value] : reputations)
		{
			if (const auto factionId = FindFaction(faction))
				pub::Reputation::SetReputation(playerReputation, *factionId, value);
		}
		return {};
	}

	/** @brief Sets what a faction thinks of a player. */
	cpp::result<void, Error> SetRep(const PlayerRef& player, const std::wstring& repGroup, float value)
	{
		const auto nickname = ToNarrow(repGroup);
		const auto factionId = FindFaction(nickname);
		if (!factionId)
			return cpp::fail(Error::InvalidRepGroup);

		ClientId client = Hk::Client::ExtractClientID(player);
		if (client == UINT_MAX)
			return CharacterEditor::Change(player, [&](CharacterDetails& details) { details.reputation[ToLower(nickname)] = value; });

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);
		pub::Reputation::SetReputation(playerReputation, *factionId, value);
		return {};
	}

	/** @brief Finds what a faction thinks of a player. */
	cpp::result<float, Error> GetRep(const PlayerRef& player, const IdOrName& repGroup)
	{
		const auto* nickname = std::get_if<std::wstring>(&repGroup);
		const auto factionId = nickname ? FindFaction(ToNarrow(*nickname)) : std::get<uint>(repGroup);
		if (!factionId)
			return cpp::fail(Error::InvalidRepGroup);

		ClientId client = Hk::Client::ExtractClientID(player);
		if (client == UINT_MAX)
		{
			const auto character = CharacterEditor::Read(player);
			if (character.has_error())
				return cpp::fail(character.error());
			const auto& reputations = character.value().reputation;
			const auto found = std::ranges::find_if(reputations, [&](const auto& reputation) { return FindFaction(reputation.first) == factionId; });
			if (found == reputations.end())
				return cpp::fail(Error::InvalidRepGroup);
			return found->second;
		}

		int playerReputation = 0;
		pub::Player::GetRep(client, playerReputation);
		float playerFactionReputation = 0;
		pub::Reputation::GetGroupFeelingsTowards(playerReputation, *factionId, playerFactionReputation);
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
