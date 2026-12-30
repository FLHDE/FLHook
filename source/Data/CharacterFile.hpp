#pragma once
#include "Global.hpp"

/**
 * @brief The content of the file of a character. Only the section [Player] can be changed, and everything that is not changed stays as it was. This doesn't use
 * the game, so every thread can use it.
 */
class CharacterFile
{
	/** @brief A line of the section. */
	struct Line
	{
		std::string key; // in lower case, or empty if the line has no value
		std::string text;
	};

	std::string before_; // up to the title of the section
	std::vector<Line> lines_;
	std::string after_; // the sections after it
	bool isValid_ = false;

  public:
	/**
	 * @brief Takes a text apart.
	 * @param text The content of the file, which is not encrypted.
	 */
	explicit CharacterFile(const std::string& text);

	/**
	 * @brief Reads a file, also if it is encrypted.
	 * @param path The path of the file.
	 * @return The content, which is not valid if the file can't be read.
	 */
	static CharacterFile Read(const std::filesystem::path& path);

	/**
	 * @brief Replaces a file. If this fails, the old one is still there.
	 * @param path The path of the file.
	 * @param encrypt Whether it is encrypted.
	 * @return False if it did not work.
	 */
	bool Write(const std::filesystem::path& path, bool encrypt) const;

	/**
	 * @brief Checks whether this can be a character.
	 * @return False if there is no section [Player].
	 */
	bool IsValid() const { return isValid_; }

	/**
	 * @brief Puts the text together again.
	 * @return The content of the file.
	 */
	std::string ToText() const;

	/**
	 * @brief Finds a value.
	 * @param key The name of the value, in lower case.
	 * @return The first value with this name, or an empty text.
	 */
	std::string Get(const std::string& key) const;

	/**
	 * @brief Finds all values with a name, for example all pieces of equipment.
	 * @param key The name of the values, in lower case.
	 * @return The values.
	 */
	std::vector<std::string> GetAll(const std::string& key) const;

	/**
	 * @brief Replaces all values with a name. The new ones are where the first of the old ones was, or at the end.
	 * @param key The name of the values, in lower case.
	 * @param values The new values. If there are none, the old ones are only removed.
	 */
	void Set(const std::string& key, const std::vector<std::string>& values);
};
