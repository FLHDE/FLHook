#pragma once

// Values that FLHook and plugins keep in the files of characters

#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Types.hpp>

#include <cstdint>
#include <string>
#include <variant>

namespace Hk::Ini
{
	/**
	 * @brief Writes a value to the file of a character.
	 * @param player The player, as client ID or name of the character.
	 * @param wscKey The name of the value.
	 * @param wscValue The value.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> WriteToPlayerFile(const std::variant<uint, std::wstring>& player, const std::wstring& wscKey, const std::wstring& wscValue);

	/**
	 * @brief Remembers something about a character. It is stored in the file of the character when the server saves it.
	 * @param client The player.
	 * @param name The name of the value.
	 * @param value The value.
	 */
	DLL void SetCharacterIni(ClientId client, const std::wstring& name, std::wstring value);

	/**
	 * @brief Reads what is remembered about a character.
	 * @param client The player.
	 * @param name The name of the value.
	 * @return The value, or an empty text.
	 */
	DLL std::wstring GetCharacterIniString(ClientId client, const std::wstring& name);

	/**
	 * @brief Reads what is remembered about a character.
	 * @param client The player.
	 * @param name The name of the value.
	 * @return True for "true" and "1".
	 */
	DLL bool GetCharacterIniBool(ClientId client, const std::wstring& name);

	/**
	 * @brief Reads what is remembered about a character.
	 * @param client The player.
	 * @param name The name of the value.
	 * @return The value, or 0.
	 */
	DLL int GetCharacterIniInt(ClientId client, const std::wstring& name);

	/**
	 * @brief Reads what is remembered about a character.
	 * @param client The player.
	 * @param name The name of the value.
	 * @return The value, or 0.
	 */
	DLL uint GetCharacterIniUint(ClientId client, const std::wstring& name);

	/**
	 * @brief Reads what is remembered about a character.
	 * @param client The player.
	 * @param name The name of the value.
	 * @return The value, or 0.
	 */
	DLL float GetCharacterIniFloat(ClientId client, const std::wstring& name);

	/**
	 * @brief Reads what is remembered about a character.
	 * @param client The player.
	 * @param name The name of the value.
	 * @return The value, or 0.
	 */
	DLL double GetCharacterIniDouble(ClientId client, const std::wstring& name);

	/**
	 * @brief Reads what is remembered about a character.
	 * @param client The player.
	 * @param name The name of the value.
	 * @return The value, or 0.
	 */
	DLL int64_t GetCharacterIniInt64(ClientId client, const std::wstring& name);
} // namespace Hk::Ini
