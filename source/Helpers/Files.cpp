#include "Global.hpp"

// Names of characters can have letters that are not in the code page of the computer. In INI files they are written as four digits for each letter.

/**
 * @brief Writes a text so that it can be in an INI file with any letters.
 * @param text The text.
 * @return Four hexadecimal digits for each letter.
 */
static std::string EncodeText(const std::wstring& text)
{
	std::string encoded;
	for (const wchar_t letter : text)
		encoded += std::format("{:04X}", static_cast<uint>(letter));
	return encoded;
}

/**
 * @brief Reads a text that EncodeText has written.
 * @param encoded The digits.
 * @return The text.
 */
static std::wstring DecodeText(const std::string& encoded)
{
	std::wstring text;
	for (size_t position = 0; position + 4 <= encoded.size(); position += 4)
	{
		uint letter = 0;
		if (const char* end = encoded.data() + position + 4; std::from_chars(encoded.data() + position, end, letter, 16).ptr != end)
			break;
		text += static_cast<wchar_t>(letter);
	}
	return text;
}

/** @brief Reads a text from an INI file. */
std::string IniGetS(const std::string& file, const std::string& section, const std::string& key, const std::string& defaultValue)
{
	char buffer[2048 * 2];
	GetPrivateProfileString(section.c_str(), key.c_str(), defaultValue.c_str(), buffer, sizeof(buffer), file.c_str());
	return buffer;
}

/** @brief Reads a whole number from an INI file. */
int IniGetI(const std::string& file, const std::string& section, const std::string& key, int defaultValue)
{
	return GetPrivateProfileInt(section.c_str(), key.c_str(), defaultValue, file.c_str());
}

/** @brief Reads a number from an INI file. */
float IniGetF(const std::string& file, const std::string& section, const std::string& key, float defaultValue)
{
	char buffer[2048 * 2];
	GetPrivateProfileString(section.c_str(), key.c_str(), std::to_string(defaultValue).c_str(), buffer, sizeof(buffer), file.c_str());
	return std::strtof(buffer, nullptr);
}

/** @brief Reads "yes" or "true" from an INI file. */
bool IniGetB(const std::string& file, const std::string& section, const std::string& key, bool defaultValue)
{
	std::string value = ToLower(IniGetS(file, section, key, defaultValue ? "true" : "false"));
	return value.compare("yes") == 0 || value.compare("true") == 0;
}

/** @brief Writes a value to an INI file. */
void IniWrite(const std::string& file, const std::string& section, const std::string& key, const std::string& value)
{
	WritePrivateProfileString(section.c_str(), key.c_str(), value.c_str(), file.c_str());
}

/** @brief Writes a text to an INI file, encoded so that it can have any letters. */
void IniWriteW(const std::string& file, const std::string& section, const std::string& key, const std::wstring& value)
{
	IniWrite(file, section, key, EncodeText(value));
}

/** @brief Reads a text that IniWriteW has written. */
std::wstring IniGetWS(const std::string& file, const std::string& section, const std::string& key, const std::wstring& defaultValue)
{
	const std::string value = IniGetS(file, section, key, "");
	return value.empty() ? defaultValue : DecodeText(value);
}

/** @brief Deletes a value of an INI file. */
void IniDelete(const std::string& file, const std::string& section, const std::string& key)
{
	WritePrivateProfileString(section.c_str(), key.c_str(), nullptr, file.c_str());
}

/** @brief Deletes a section of an INI file. */
void IniDelSection(const std::string& file, const std::string& section)
{
	WritePrivateProfileString(section.c_str(), nullptr, nullptr, file.c_str());
}

/** @brief Writes a line to an INI file, encoded so that it can have any letters. */
void IniWriteLineW(FILE* file, const std::string& name, const std::wstring& value)
{
	fprintf(file, "%s=%s\n", name.c_str(), EncodeText(value).c_str());
}

/** @brief Reads a text that IniWriteLineW has written. */
void IniReadValueW(INI_Reader& ini, std::wstring& value)
{
	value = DecodeText(ini.get_value_string());
}

/** @brief Checks whether there is a file. */
BOOL FileExists(LPCTSTR path)
{
	DWORD attributes = GetFileAttributes(path);

	return (attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY));
}
