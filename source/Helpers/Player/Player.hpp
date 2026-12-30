#pragma once
#include "Global.hpp"
#include "Data/CharacterFile.hpp"
#include "Helpers/Helpers.hpp"

// What the files in this folder share. The functions for plugins are in include/FLHook/Helpers/Player.hpp.

/**
 * @brief For functions that only work for players who are online: returns the error to the caller if they are not.
 * @param client The player, or UINT_MAX.
 */
#define RETURN_IF_OFFLINE(client)                       \
	do                                                  \
	{                                                   \
		if ((client) == UINT_MAX)                       \
			return cpp::fail(Error::PlayerNotLoggedIn); \
	} while (false)

namespace Hk::Player
{
	/**
	 * @brief Finds the file of a character, which is the active one if the player is given by client ID.
	 * @param player The player, as client ID or name of the character.
	 * @return The path, or an error.
	 */
	cpp::result<std::string, Error> GetCharFilePath(const PlayerRef& player);

	/**
	 * @brief Calls a function with the path of the file of a character, or of a decrypted copy if the file is encrypted.
	 * @param player The player, as client ID or name of the character.
	 * @param read The function.
	 * @return What the function returns, or an error.
	 */
	template<typename F>
	cpp::result<std::invoke_result_t<F, const std::string&>, Error> ReadFromCharFile(const PlayerRef& player, const F& read)
	{
		const auto file = GetCharFilePath(player);
		if (file.has_error())
			return cpp::fail(file.error());

		if (!Hk::Client::IsEncoded(file.value()))
			return read(file.value());

		const std::string copy = file.value() + ".ini";
		if (!FlcDecodeFile(file.value().c_str(), copy.c_str()))
			return cpp::fail(Error::CouldNotDecodeCharFile);

		auto result = read(copy);
		DeleteFile(copy.c_str());
		return result;
	}

	/**
	 * @brief Finds all characters on an account.
	 * @param account The account.
	 * @return Their names.
	 */
	std::vector<std::wstring> GetCharacters(const CAccount* account);

	/**
	 * @brief Checks whether an account has room for more characters.
	 * @param account The account.
	 * @param count How many more.
	 * @return True if that is the case.
	 */
	bool HasRoomFor(const CAccount* account, size_t count);

	/**
	 * @brief Checks whether many of a good are one item in a ship, for example commodities, but not weapons.
	 * @param good The good.
	 * @return True if that is the case.
	 */
	bool IsCombinable(const GoodInfo* good);

	/**
	 * @brief Changes the file of a character. The server overwrites it as long as the player is online, and only reads the files of an account when somebody
	 * logs in. So whoever is on the account is kicked first. The file as it was before is kept, so that RestoreCharFile can undo the change.
	 * @param character The name of the character.
	 * @param edit Changes the content. If it returns an error, the file stays as it is.
	 * @return An error if it did not work.
	 */
	cpp::result<void, Error> EditCharFile(const std::wstring& character, const std::function<cpp::result<void, Error>(CharacterFile&)>& edit);

	/**
	 * @brief Undoes what EditCharFile has last changed. What the player has done since then is lost too. Doing it again brings that back.
	 * @param character The name of the character.
	 * @return An error if it did not work.
	 */
	cpp::result<void, Error> RestoreCharFile(const std::wstring& character);

	/**
	 * @brief Called when the game has found a best path. Keeps it if it is for FindBestPath.
	 * @param path The path.
	 * @return True if it is for FindBestPath, so the player must not get it.
	 */
	bool KeepBestPath(const BestPathInfo& path);

	/** @brief Called with each update. Forgets the players who were landing and whose ships are gone by now, so that they can be moved again later. */
	void CheckLandings();
} // namespace Hk::Player
