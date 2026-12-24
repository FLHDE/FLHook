#pragma once

// Converting text to numbers and back, taking it apart, and changing its encoding

#include <FLHook/Helpers/Concepts.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <algorithm>
#include <cstdlib>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

/**
 * @brief Reads a whole number.
 * @param wscStr The text.
 * @return The number, or 0 if there is none.
 */
inline int ToInt(const std::wstring& wscStr)
{
	return wcstol(wscStr.c_str(), nullptr, 10);
}

/**
 * @brief Reads a whole number.
 * @param str The text.
 * @return The number, or 0 if there is none.
 */
inline int64 ToInt64(const std::wstring& str)
{
	return str.empty() ? 0 : wcstoll(str.c_str(), nullptr, 10);
}

/**
 * @brief Reads a whole number.
 * @param wscStr The text.
 * @return The number, or 0 if there is none or it is negative.
 */
inline uint ToUInt(const std::wstring& wscStr)
{
	if (wscStr.find(L'-') != std::wstring::npos)
	{
		return 0;
	}
	return wcstoul(wscStr.c_str(), nullptr, 10);
}

/**
 * @brief Reads a number that can end with k for thousands or m for millions, e.g. "10k".
 * @param valueString The text.
 * @return The number, or 0 if there is none or it is negative. If it is too large, this is the highest possible number.
 */
inline uint MultiplyUIntBySuffix(const std::wstring& valueString)
{
	uint64 value = ToUInt(valueString);
	if (valueString.ends_with(L'k') || valueString.ends_with(L'K'))
		value *= 1'000;
	else if (valueString.ends_with(L'm') || valueString.ends_with(L'M'))
		value *= 1'000'000;

	return value > UINT_MAX ? UINT_MAX : static_cast<uint>(value);
}

/**
 * @brief Replaces the characters that have a meaning in XML.
 * @param text The text.
 * @return The text for a message with a format.
 */
inline std::wstring XMLText(const std::wstring& text)
{
	std::wstring wscRet;
	for (uint i = 0; (i < text.length()); i++)
	{
		if (text[i] == '<')
			wscRet.append(L"&#60;");
		else if (text[i] == '>')
			wscRet.append(L"&#62;");
		else if (text[i] == '&')
			wscRet.append(L"&#38;");
		else
			wscRet.append(1, text[i]);
	}

	return wscRet;
}

/**
 * @brief Removes spaces and line breaks at the start and the end.
 * @param stringInput The text.
 * @return The rest of it.
 */
template<typename Str>
Str Trim(const Str& stringInput)
    requires StringRestriction<Str>
{
	using Char = Str::value_type;
	constexpr auto trimmable = []() constexpr {
		if constexpr (std::is_same_v<Char, char>)
			return " \t\n\r";
		else if constexpr (std::is_same_v<Char, wchar_t>)
			return L" \t\n\r";
	}();

	const auto start = stringInput.find_first_not_of(trimmable);
	if (start == Str::npos)
		return Str();

	return stringInput.substr(start, stringInput.find_last_not_of(trimmable) - start + 1);
}

/**
 * @brief Replaces the names of environment variables, e.g. %USERPROFILE%.
 * @param input The text.
 * @return The text with the values of the variables.
 */
template<typename TString>
TString ExpandEnvironmentVariables(const TString& input)
{
	std::string accumulator;
	std::string output;
	bool percentFound = false;

	for (uint i = 0; i < input.length(); i++)
	{
		const auto ch = input[i];
		if (ch == '%')
		{
			if (percentFound || (input[i + 1] != '%'))
			{
				percentFound = !percentFound;
				if (percentFound)
					accumulator.clear();
				else
				{
					auto var = std::getenv(accumulator.c_str());
					accumulator = var ? var : accumulator;
					output += accumulator;
				}
			}
			else
			{
				i++; // two of them stand for one
			}
		}
		else
		{
			if (percentFound)
				accumulator += ch;
			else
				output += ch;
		}
	}

	TString ret = Trim(output);
	return ret;
}

/**
 * @brief Finds one part of a line. Several of the same separator in a row count as one.
 * @param line The line.
 * @param splitChar The character between the parts.
 * @param pos Which part, starting with 0.
 * @return The part, or an empty text.
 */
template<typename TStr>
inline TStr GetParam(const TStr& line, typename TStr::value_type splitChar, uint pos)
    requires StringRestriction<TStr>
{
	uint i = 0;
	uint j = 0;

	TStr result;
	for (i = 0, j = 0; (i <= pos) && (j < line.length()); j++)
	{
		if (line[j] == splitChar)
		{
			while (((j + 1) < line.length()) && (line[j + 1] == splitChar))
				j++; // the separator

			i++;
			continue;
		}

		if (i == pos)
			result += line[j];
	}
	return result;
}

/**
 * @brief Finds one part of a line and everything after it.
 * @param line The line.
 * @param splitChar The character between the parts.
 * @param pos Which part, starting with 0.
 * @return The rest of the line, or an empty text.
 */
template<typename TString>
TString GetParamToEnd(const TString& line, typename TString::value_type splitChar, uint pos)
    requires StringRestriction<TString>
{
	for (uint i = 0, j = 0; (i <= pos) && (j < line.length()); j++)
	{
		if (line[j] == splitChar)
		{
			while (((j + 1) < line.length()) && (line[j + 1] == splitChar))
				j++; // the separator
			i++;
			continue;
		}
		if (i == pos)
		{
			return line.substr(j);
		}
	}

	return TString();
}

/**
 * @brief Splits a text into its parts.
 * @param input The text.
 * @param splitCharacter What is between the parts.
 * @return The parts. There are none if the text has only one.
 */
template<typename TString>
auto Split(const TString& input, const TString& splitCharacter)
    requires StringRestriction<TString>
{
	auto inputCopy = input;
	size_t pos = 0;
	std::vector<TString> tokens;
	while ((pos = inputCopy.find(splitCharacter)) != TString::npos)
	{
		TString token = inputCopy.substr(0, pos);
		tokens.emplace_back(token);
		inputCopy.erase(0, pos + splitCharacter.length());
	}

	if (!inputCopy.empty() && inputCopy.size() != input.size())
	{
		tokens.emplace_back(inputCopy);
	}
	return tokens;
}

/**
 * @brief Splits a text into its parts.
 * @param input The text.
 * @param splitCharacter The character between the parts.
 * @return The parts. There are none if the text has only one.
 */
template<typename TString, typename TChar>
auto Split(const TString& input, const TChar& splitCharacter)
    requires StringRestriction<TString>
{
	return Split(input, TString(1, splitCharacter));
}

/**
 * @brief Replaces something everywhere in a text.
 * @param source The text.
 * @param searchForRaw What is replaced.
 * @param replaceWithRaw What is put there instead.
 * @return The new text.
 */
template<typename TString, typename TTStr, typename TTTStr>
TString ReplaceStr(const TString& source, const TTStr& searchForRaw, const TTTStr& replaceWithRaw)
    requires StringRestriction<TString>
{
	const TString searchFor = searchForRaw;
	const TString replaceWith = replaceWithRaw;

	uint lPos = 0, sPos = 0;

	TString result = source;
	while ((lPos = static_cast<uint>(result.find(searchFor, sPos))) != UINT_MAX)
	{
		result.replace(lPos, searchFor.length(), replaceWith);
		sPos = lPos + replaceWith.length();
	}

	return result;
}

/**
 * @brief Writes a number the way the language of Windows does, e.g. "5,000".
 * @param cash The number.
 * @return The text.
 */
template<typename T>
std::wstring ToMoneyStr(T cash)
{
	std::wstringstream ss;
	ss.imbue(std::locale(""));
	ss << std::fixed << cash;
	return ss.str();
}

/**
 * @brief Reads a number.
 * @param string The text.
 * @return The number, or 0 if there is none.
 */
inline float ToFloat(const std::wstring& string)
{
	return wcstof(string.c_str(), nullptr);
}

/**
 * @brief Changes a text to lower case.
 * @param string The text.
 * @return The new text.
 */
inline std::wstring ToLower(std::wstring string)
{
	std::transform(string.begin(), string.end(), string.begin(), towlower);
	return string;
}

/**
 * @brief Changes a text to lower case.
 * @param string The text.
 * @return The new text.
 */
inline std::string ToLower(std::string string)
{
	std::transform(string.begin(), string.end(), string.begin(), tolower);
	return string;
}

/**
 * @brief Copies a text.
 * @param wstring The text.
 * @return The copy.
 */
inline std::wstring ViewToWString(const std::wstring& wstring)
{
	return {wstring.begin(), wstring.end()};
}

/**
 * @brief Copies a text.
 * @param stringView The text.
 * @return The copy.
 */
inline std::string ViewToString(const std::string_view& stringView)
{
	return {stringView.begin(), stringView.end()};
}

/**
 * @brief Converts a text from the code page of Windows to the texts of the game.
 * @param text The text.
 * @return The converted text.
 */
inline std::wstring stows(const std::string& text)
{
	int size = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
	auto wideText = new wchar_t[size];
	MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, wideText, size);
	std::wstring wscRet = wideText;
	delete[] wideText;
	return wscRet;
}

/**
 * @brief Converts a text of the game to the code page of Windows. Letters that it does not have become question marks.
 * @param text The text.
 * @return The converted text.
 */
inline std::string wstos(const std::wstring& text)
{
	const int iLen = static_cast<int>(text.length()) + 1;
	auto szBuf = new char[iLen];
	WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, szBuf, iLen, nullptr, nullptr);
	std::string scRet = szBuf;
	delete[] szBuf;
	return scRet;
}

// stows and wstos use the code page of the computer. These two are for text that is always UTF-8, such as JSON files.

/**
 * @brief Converts a text from UTF-8.
 * @param text The text.
 * @return The converted text.
 */
inline std::wstring Utf8ToWString(const std::string& text)
{
	const int length = static_cast<int>(text.length());
	std::wstring result(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), length, nullptr, 0), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.c_str(), length, result.data(), static_cast<int>(result.length()));
	return result;
}

/**
 * @brief Converts a text to UTF-8, which has all letters.
 * @param text The text.
 * @return The converted text.
 */
inline std::string WStringToUtf8(const std::wstring& text)
{
	const int length = static_cast<int>(text.length());
	std::string result(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, nullptr, 0, nullptr, nullptr), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, result.data(), static_cast<int>(result.length()), nullptr, nullptr);
	return result;
}

/**
 * @brief Converts a text to the other of the two types.
 * @param str The text.
 * @return The converted text.
 */
template<typename TStr>
auto strswa(TStr str)
    requires StringRestriction<TStr>
{
	if constexpr (std::is_same_v<TStr, std::string>)
	{
		return stows(str);
	}
	else
	{
		return wstos(str);
	}
}

// The game was built with a compiler that did not know wchar_t yet, so its functions have unsigned short instead.

/**
 * @brief Converts a text of the game, without copying it.
 * @param val The text.
 * @return The same text.
 */
inline const wchar_t* ToWChar(const ushort* val)
{
	return reinterpret_cast<const wchar_t*>(val);
}

/**
 * @brief Converts a text of the game, without copying it.
 * @param val The text.
 * @return The same text.
 */
inline wchar_t* ToWChar(ushort* val)
{
	return reinterpret_cast<wchar_t*>(val);
}

/**
 * @brief Converts a text for the game, without copying it.
 * @param val The text.
 * @return The same text.
 */
inline const ushort* ToUShort(const wchar_t* val)
{
	return reinterpret_cast<const ushort*>(val);
}

/**
 * @brief Converts a text for the game, without copying it.
 * @param val The text.
 * @return The same text.
 */
inline ushort* ToUShort(wchar_t* val)
{
	return reinterpret_cast<ushort*>(val);
}

/**
 * @brief Converts a text of the game for std::format, which can't handle a null. Players.GetActiveCharacterName returns one for a client with no character
 * selected, which happens around connect and disconnect.
 * @param val The text, or null.
 * @return The same text, or "unknown".
 */
inline const wchar_t* ToWCharSafe(const ushort* val)
{
	return val ? ToWChar(val) : L"unknown";
}

/**
 * @brief Joins several values into one text.
 * @param args The values.
 * @return The text.
 */
template<typename... Ts>
std::string cat(Ts&&... args)
{
	std::ostringstream oss;
	(oss << ... << std::forward<Ts>(args));
	return oss.str();
}
