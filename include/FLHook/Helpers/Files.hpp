#pragma once

#include <FLHook/FLCore.hpp>

#include <cstdio>
#include <string>
#include <variant>

/**
 * @brief Checks whether there is a file. A folder does not count.
 * @param path The path of the file.
 * @return True if that is the case.
 */
DLL BOOL FileExists(LPCTSTR path);

/**
 * @brief Finds a file next to the file of a character.
 * @param player The player, as client ID or name of the character.
 * @param extension What comes after the name of the file of the character, e.g. ".ini".
 * @return The path, or an empty text if there is no such character.
 */
DLL std::string GetUserFilePath(const PlayerRef& player, const std::string& extension);

/**
 * @brief Writes a text so that it can be in an INI file with any letters. The game does the same with the names of characters.
 * @param text The text.
 * @return Four hexadecimal digits for each letter.
 */
DLL std::string EncodeText(const std::wstring& text);

/**
 * @brief Reads a text that EncodeText has written.
 * @param encoded The digits.
 * @return The text.
 */
DLL std::wstring DecodeText(const std::string& encoded);

/**
 * @brief Reads a text from an INI file.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 * @param defaultValue What is returned if it is not there.
 * @return The value.
 */
DLL std::string IniGetS(const std::string& file, const std::string& section, const std::string& key, const std::string& defaultValue);

/**
 * @brief Reads a whole number from an INI file.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 * @param defaultValue What is returned if it is not there.
 * @return The value.
 */
DLL int IniGetI(const std::string& file, const std::string& section, const std::string& key, int defaultValue);

/**
 * @brief Reads "yes" or "true" from an INI file.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 * @param defaultValue What is returned if it is not there.
 * @return The value.
 */
DLL bool IniGetB(const std::string& file, const std::string& section, const std::string& key, bool defaultValue);

/**
 * @brief Writes a value to an INI file.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 * @param value The value.
 */
DLL void IniWrite(const std::string& file, const std::string& section, const std::string& key, const std::string& value);

/**
 * @brief Deletes a section of an INI file.
 * @param file The file.
 * @param section The section.
 */
DLL void IniDelSection(const std::string& file, const std::string& section);

/**
 * @brief Deletes a value of an INI file.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 */
DLL void IniDelete(const std::string& file, const std::string& section, const std::string& key);

/**
 * @brief Writes a text to an INI file, encoded so that it can have any letters.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 * @param value The value.
 */
DLL void IniWriteW(const std::string& file, const std::string& section, const std::string& key, const std::wstring& value);

/**
 * @brief Reads a text that IniWriteW has written.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 * @param defaultValue What is returned if it is not there.
 * @return The value.
 */
DLL std::wstring IniGetWS(const std::string& file, const std::string& section, const std::string& key, const std::wstring& defaultValue);

/**
 * @brief Reads a number from an INI file.
 * @param file The file.
 * @param section The section.
 * @param key The name of the value.
 * @param defaultValue What is returned if it is not there.
 * @return The value.
 */
DLL float IniGetF(const std::string& file, const std::string& section, const std::string& key, float defaultValue);

/**
 * @brief Writes a line to an INI file, encoded so that it can have any letters.
 * @param file The open file.
 * @param name The name of the value.
 * @param value The value.
 */
DLL void IniWriteLineW(FILE* file, const std::string& name, const std::wstring& value);

/**
 * @brief Reads a text that IniWriteLineW has written.
 * @param ini The open INI file.
 * @param value Receives the value.
 */
DLL void IniReadValueW(INI_Reader& ini, std::wstring& value);
