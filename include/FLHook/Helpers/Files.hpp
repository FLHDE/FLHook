#pragma once

#include <FLHook/FLCore.hpp>

#include <cstdio>
#include <string>
#include <variant>

/**
 * @brief Checks whether there is a file. A folder does not count.
 * @param szPath The path of the file.
 * @return True if that is the case.
 */
DLL BOOL FileExists(LPCTSTR szPath);

/**
 * @brief Finds a file next to the file of a character.
 * @param player The player, as client ID or name of the character.
 * @param scExtension What comes after the name of the file of the character, e.g. ".ini".
 * @return The path, or an empty text if there is no such character.
 */
DLL std::string GetUserFilePath(const std::variant<uint, std::wstring>& player, const std::string& scExtension);

/**
 * @brief Reads a text from an INI file.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 * @param scDefault What is returned if it is not there.
 * @return The value.
 */
DLL std::string IniGetS(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::string& scDefault);

/**
 * @brief Reads a whole number from an INI file.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 * @param iDefault What is returned if it is not there.
 * @return The value.
 */
DLL int IniGetI(const std::string& scFile, const std::string& scApp, const std::string& scKey, int iDefault);

/**
 * @brief Reads "yes" or "true" from an INI file.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 * @param bDefault What is returned if it is not there.
 * @return The value.
 */
DLL bool IniGetB(const std::string& scFile, const std::string& scApp, const std::string& scKey, bool bDefault);

/**
 * @brief Writes a value to an INI file.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 * @param scValue The value.
 */
DLL void IniWrite(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::string& scValue);

/**
 * @brief Deletes a section of an INI file.
 * @param scFile The file.
 * @param scApp The section.
 */
DLL void IniDelSection(const std::string& scFile, const std::string& scApp);

/**
 * @brief Deletes a value of an INI file.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 */
DLL void IniDelete(const std::string& scFile, const std::string& scApp, const std::string& scKey);

/**
 * @brief Writes a text to an INI file, encoded so that it can have any letters.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 * @param wscValue The value.
 */
DLL void IniWriteW(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::wstring& wscValue);

/**
 * @brief Reads a text that IniWriteW has written.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 * @param wscDefault What is returned if it is not there.
 * @return The value.
 */
DLL std::wstring IniGetWS(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::wstring& wscDefault);

/**
 * @brief Reads a number from an INI file.
 * @param scFile The file.
 * @param scApp The section.
 * @param scKey The name of the value.
 * @param fDefault What is returned if it is not there.
 * @return The value.
 */
DLL float IniGetF(const std::string& scFile, const std::string& scApp, const std::string& scKey, float fDefault);

/**
 * @brief Writes a line to an INI file, encoded so that it can have any letters.
 * @param file The open file.
 * @param parmname The name of the value.
 * @param in The value.
 */
DLL void ini_write_wstring(FILE* file, const std::string& parmname, const std::wstring& in);

/**
 * @brief Reads a text that ini_write_wstring has written.
 * @param ini The open INI file.
 * @param wscValue Receives the value.
 */
DLL void ini_get_wstring(INI_Reader& ini, std::wstring& wscValue);
