#pragma once
#include "Global.hpp"

// Functions of the namespace Hk that only FLHook itself uses. Those for plugins are in include/FLHook/Helpers.

namespace Hk
{
	namespace Ini
	{
		/**
		 * @brief Forgets the values of a character, when the player leaves.
		 * @param client The player.
		 */
		void CharacterClearClientInfo(ClientId client);

		/**
		 * @brief Writes the values of a character for the file that the server saves.
		 * @param client The player.
		 * @return The section [flhook].
		 */
		std::string GetSavedLines(ClientId client);

		/**
		 * @brief Reads the values of the character that a player has selected.
		 * @param characterId The character.
		 * @param client The player.
		 */
		void CharacterSelect(const CHARACTER_ID& characterId, ClientId client);
	} // namespace Ini

	namespace Message
	{
		/**
		 * @brief Checks whether a player ignores somebody with /ignore. Entries with the flag "p" only apply to private messages.
		 * @param client The player.
		 * @param sender The name of the other player.
		 * @param isPrivate Whether it is about a private message.
		 * @return True if that is the case.
		 */
		bool IsIgnored(ClientId client, const std::wstring& sender, bool isPrivate);

		/**
		 * @brief Finds the font that a player has chosen with /set chatfont.
		 * @param client The player.
		 * @return The end of the data in a TRA tag.
		 */
		std::wstring GetChatFormat(ClientId client);
	} // namespace Message

	namespace Personalities
	{
		/** @brief Reads the pilots of the game, which are how NPCs fly and fight. */
		void LoadPersonalities();
	} // namespace Personalities

	namespace Client
	{
		/**
		 * @brief Finds a player.
		 * @param player The player, as client ID or name of the character.
		 * @return The client ID, or UINT_MAX if the player is not online.
		 */
		uint ExtractClientID(const PlayerRef& player);

		/**
		 * @brief Finds the name of a character.
		 * @param player The player, as client ID or name of the character.
		 * @return The name, or an error if the player has left or has not chosen a character yet. A character that is not online doesn't have to exist.
		 */
		cpp::result<std::wstring, Error> ExtractCharacterName(const PlayerRef& player);

		/**
		 * @brief Finds the account of a character.
		 * @param player The player, as client ID or name of the character.
		 * @return The account. It is null if there is no player with this client ID, or an error.
		 */
		cpp::result<CAccount*, Error> ExtractAccount(const PlayerRef& player);
	} // namespace Client
} // namespace Hk
