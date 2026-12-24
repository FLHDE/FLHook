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
	for (size_t pos = 0; pos + 4 <= encoded.size(); pos += 4)
	{
		uint letter = 0;
		const char* end = encoded.data() + pos + 4;
		if (std::from_chars(encoded.data() + pos, end, letter, 16).ptr != end)
			break;
		text += static_cast<wchar_t>(letter);
	}
	return text;
}

std::string IniGetS(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::string& scDefault)
{
	char szRet[2048 * 2];
	GetPrivateProfileString(scApp.c_str(), scKey.c_str(), scDefault.c_str(), szRet, sizeof(szRet), scFile.c_str());
	return szRet;
}

int IniGetI(const std::string& scFile, const std::string& scApp, const std::string& scKey, int iDefault)
{
	return GetPrivateProfileInt(scApp.c_str(), scKey.c_str(), iDefault, scFile.c_str());
}

float IniGetF(const std::string& scFile, const std::string& scApp, const std::string& scKey, float fDefault)
{
	char szRet[2048 * 2];
	GetPrivateProfileString(scApp.c_str(), scKey.c_str(), std::to_string(fDefault).c_str(), szRet, sizeof(szRet), scFile.c_str());
	return std::strtof(szRet, nullptr);
}

bool IniGetB(const std::string& scFile, const std::string& scApp, const std::string& scKey, bool bDefault)
{
	std::string val = ToLower(IniGetS(scFile, scApp, scKey, bDefault ? "true" : "false"));
	return val.compare("yes") == 0 || val.compare("true") == 0;
}

void IniWrite(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::string& scValue)
{
	WritePrivateProfileString(scApp.c_str(), scKey.c_str(), scValue.c_str(), scFile.c_str());
}

void IniWriteW(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::wstring& wscValue)
{
	IniWrite(scFile, scApp, scKey, EncodeText(wscValue));
}

std::wstring IniGetWS(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::wstring& wscDefault)
{
	const std::string value = IniGetS(scFile, scApp, scKey, "");
	return value.empty() ? wscDefault : DecodeText(value);
}

void IniDelete(const std::string& scFile, const std::string& scApp, const std::string& scKey)
{
	WritePrivateProfileString(scApp.c_str(), scKey.c_str(), nullptr, scFile.c_str());
}

void IniDelSection(const std::string& scFile, const std::string& scApp)
{
	WritePrivateProfileString(scApp.c_str(), nullptr, nullptr, scFile.c_str());
}

void ini_write_wstring(FILE* file, const std::string& parmname, const std::wstring& in)
{
	fprintf(file, "%s=%s\n", parmname.c_str(), EncodeText(in).c_str());
}

void ini_get_wstring(INI_Reader& ini, std::wstring& wscValue)
{
	wscValue = DecodeText(ini.get_value_string());
}

BOOL FileExists(LPCTSTR szPath)
{
	DWORD dwAttrib = GetFileAttributes(szPath);

	return (dwAttrib != INVALID_FILE_ATTRIBUTES && !(dwAttrib & FILE_ATTRIBUTE_DIRECTORY));
}
