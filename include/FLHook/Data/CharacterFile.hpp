#pragma once

#include <FLHook/Export.hpp>

#include <filesystem>
#include <map>
#include <string>
#include <vector>

/**
 * @brief The content of the file of a character. What is not changed stays as it was. The server overwrites the file as long as the player is online, so
 * a change has to wait until they are gone, for example with OfflineChanges.
 */
class CharacterFile
{
	/** @brief A line of the file. */
	struct Line
	{
		std::string section; // in lower case, or empty before the first one
		std::string key;     // in lower case, or empty if the line has no value
		std::string text;
	};

	std::vector<Line> lines_;

  public:
	/**
	 * @brief Takes a text apart.
	 * @param text The content of the file, which is not encrypted.
	 */
	DLL explicit CharacterFile(const std::string& text);

	/**
	 * @brief Reads a file, also if it is encrypted. Every thread can do this.
	 * @param path The path of the file.
	 * @return The content, which is not valid if the file can't be read.
	 */
	DLL static CharacterFile Read(const std::filesystem::path& path);

	/**
	 * @brief Replaces a file, and encrypts it unless the server is set up not to. If this fails, the old one is still there.
	 * @param path The path of the file.
	 * @return False if it did not work, or if this is no character.
	 */
	DLL bool Write(const std::filesystem::path& path) const;

	/**
	 * @brief Checks whether this can be a character.
	 * @return False if there is no section [Player].
	 */
	DLL bool IsValid() const;

	/**
	 * @brief Puts the text together again.
	 * @return The content of the file.
	 */
	DLL std::string ToText() const;

	/**
	 * @brief Finds a value.
	 * @param key The name of the value, in lower case.
	 * @param section The section, in lower case.
	 * @return The first value with this name, or an empty text.
	 */
	DLL std::string Get(const std::string& key, const std::string& section = "player") const;

	/**
	 * @brief Finds all values with a name, for example all pieces of equipment.
	 * @param key The name of the values, in lower case.
	 * @param section The section, in lower case.
	 * @return The values.
	 */
	DLL std::vector<std::string> GetAll(const std::string& key, const std::string& section = "player") const;

	/**
	 * @brief Finds all values of a section in which each name is only there once.
	 * @param section The section, in lower case.
	 * @return The values with their names, which can have capital letters.
	 */
	DLL std::map<std::string, std::string> GetSection(const std::string& section) const;

	/**
	 * @brief Replaces all values with a name in the section [Player]. The new ones are where the first of the old ones was, or at the end.
	 * @param key The name of the values, in lower case.
	 * @param values The new values. If there are none, the old ones are only removed.
	 */
	DLL void Set(const std::string& key, const std::vector<std::string>& values);

	/**
	 * @brief Finds the name of the character.
	 * @return The name.
	 */
	DLL std::wstring GetName() const;

	/**
	 * @brief Changes the name of the character.
	 * @param name The new name.
	 */
	DLL void SetName(const std::wstring& name);
};
