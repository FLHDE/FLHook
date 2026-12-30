#pragma once

// Converting text to numbers and back, taking it apart, and changing its encoding

#include <FLHook/Helpers/Concepts.hpp>
#include <FLHook/Types.hpp>
#include <FLHook/Windows.hpp>

#include <algorithm>
#include <concepts>
#include <cstdlib>
#include <format>
#include <sstream>
#include <string>
#include <string_view>
#include <vector>

/**
 * @brief Checks whether a text only has digits.
 * @param text The text.
 * @return True if that is the case, and if there is at least one.
 */
template<typename TString>
bool IsNumber(const TString& text)
{
	return !text.empty() && std::ranges::all_of(text, [](const auto letter) { return letter >= '0' && letter <= '9'; });
}

/**
 * @brief Reads a whole number.
 * @param text The text.
 * @return The number, or 0 if there is none.
 */
inline int ToInt(const std::wstring& text)
{
	return wcstol(text.c_str(), nullptr, 10);
}

/**
 * @brief Reads a whole number.
 * @param text The text.
 * @return The number, or 0 if there is none.
 */
inline int ToInt(const std::string& text)
{
	return strtol(text.c_str(), nullptr, 10);
}

/**
 * @brief Reads a whole number.
 * @param text The text.
 * @return The number, or 0 if there is none.
 */
inline int64 ToInt64(const std::wstring& text)
{
	return text.empty() ? 0 : wcstoll(text.c_str(), nullptr, 10);
}

/**
 * @brief Reads a whole number.
 * @param text The text.
 * @return The number, or 0 if there is none or it is negative.
 */
inline uint ToUInt(const std::wstring& text)
{
	if (text.find(L'-') != std::wstring::npos)
	{
		return 0;
	}
	return wcstoul(text.c_str(), nullptr, 10);
}

/**
 * @brief Reads a whole number.
 * @param text The text.
 * @return The number, or 0 if there is none or it is negative.
 */
inline uint ToUInt(const std::string& text)
{
	return text.find('-') == std::string::npos ? strtoul(text.c_str(), nullptr, 10) : 0;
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
	std::wstring result;
	for (uint i = 0; (i < text.length()); i++)
	{
		if (text[i] == '<')
			result.append(L"&#60;");
		else if (text[i] == '>')
			result.append(L"&#62;");
		else if (text[i] == '&')
			result.append(L"&#38;");
		else
			result.append(1, text[i]);
	}

	return result;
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
		const auto letter = input[i];
		if (letter == '%')
		{
			if (percentFound || (input[i + 1] != '%'))
			{
				percentFound = !percentFound;
				if (percentFound)
					accumulator.clear();
				else
				{
					auto variable = std::getenv(accumulator.c_str());
					accumulator = variable ? variable : accumulator;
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
				accumulator += letter;
			else
				output += letter;
		}
	}

	TString result = Trim(output);
	return result;
}

/**
 * @brief Finds one part of a line. Several of the same separator in a row count as one.
 * @param line The line.
 * @param separator The character between the parts.
 * @param index Which part, starting with 0.
 * @return The part, or an empty text.
 */
template<typename TStr>
inline TStr GetParam(const TStr& line, typename TStr::value_type separator, uint index)
    requires StringRestriction<TStr>
{
	uint i = 0;
	uint position = 0;

	TStr result;
	for (i = 0, position = 0; (i <= index) && (position < line.length()); position++)
	{
		if (line[position] == separator)
		{
			while (((position + 1) < line.length()) && (line[position + 1] == separator))
				position++; // the separator

			i++;
			continue;
		}

		if (i == index)
			result += line[position];
	}
	return result;
}

/**
 * @brief Finds one part of a line and everything after it.
 * @param line The line.
 * @param separator The character between the parts.
 * @param index Which part, starting with 0.
 * @return The rest of the line, or an empty text.
 */
template<typename TString>
TString GetParamToEnd(const TString& line, typename TString::value_type separator, uint index)
    requires StringRestriction<TString>
{
	for (uint i = 0, position = 0; (i <= index) && (position < line.length()); position++)
	{
		if (line[position] == separator)
		{
			while (((position + 1) < line.length()) && (line[position + 1] == separator))
				position++; // the separator
			i++;
			continue;
		}
		if (i == index)
		{
			return line.substr(position);
		}
	}

	return TString();
}

/**
 * @brief Splits a text into its parts.
 * @param input The text.
 * @param separator What is between the parts.
 * @return The parts. There are none if the text has only one.
 */
template<typename TString>
auto Split(const TString& input, const TString& separator)
    requires StringRestriction<TString>
{
	auto inputCopy = input;
	size_t position = 0;
	std::vector<TString> tokens;
	while ((position = inputCopy.find(separator)) != TString::npos)
	{
		TString token = inputCopy.substr(0, position);
		tokens.emplace_back(token);
		inputCopy.erase(0, position + separator.length());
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
 * @param separator The character between the parts.
 * @return The parts. There are none if the text has only one.
 */
template<typename TString, typename TChar>
auto Split(const TString& input, const TChar& separator)
    requires StringRestriction<TString>
{
	return Split(input, TString(1, separator));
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

	uint foundPosition = 0, startPosition = 0;

	TString result = source;
	while ((foundPosition = static_cast<uint>(result.find(searchFor, startPosition))) != UINT_MAX)
	{
		result.replace(foundPosition, searchFor.length(), replaceWith);
		startPosition = foundPosition + replaceWith.length();
	}

	return result;
}

/**
 * @brief Writes a large number so that it can be read easily.
 * @param cash The number.
 * @return For example "5,000".
 */
template<std::integral T>
std::wstring ToMoneyStr(T cash)
{
	auto text = std::to_wstring(cash);
	const int first = text.starts_with(L'-') ? 1 : 0;
	for (int i = static_cast<int>(text.size()) - 3; i > first; i -= 3)
		text.insert(i, 1, L',');
	return text;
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
 * @brief Reads a number.
 * @param string The text.
 * @return The number, or 0 if there is none.
 */
inline float ToFloat(const std::string& string)
{
	return strtof(string.c_str(), nullptr);
}

/**
 * @brief Changes a text to lower case.
 * @param string The text.
 * @return The new text.
 */
inline std::wstring ToLower(std::wstring string)
{
	std::ranges::transform(string, string.begin(), towlower);
	return string;
}

/**
 * @brief Changes a text to lower case.
 * @param string The text.
 * @return The new text.
 */
inline std::string ToLower(std::string string)
{
	std::ranges::transform(string, string.begin(), [](unsigned char letter) { return static_cast<char>(tolower(letter)); });
	return string;
}

/**
 * @brief Compares two texts, for example nicknames. Small and large letters are the same.
 * @param left The first text.
 * @param right The second text.
 * @return True if they are the same.
 */
inline bool IsSameText(const std::string& left, const std::string& right)
{
	return _stricmp(left.c_str(), right.c_str()) == 0;
}

/**
 * @brief Compares two texts to sort them. Small and large letters are the same.
 * @param left The first text.
 * @param right The second text.
 * @return True if the first one comes before the second one.
 */
inline bool IsTextBefore(const std::string& left, const std::string& right)
{
	return _stricmp(left.c_str(), right.c_str()) < 0;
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
inline std::wstring ToWide(const std::string& text)
{
	// Without a length, the text ends at the first zero, which is counted too
	const int size = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
	std::wstring result(size, L'\0');
	MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, result.data(), size);
	result.resize(std::max(size - 1, 0));
	return result;
}

/**
 * @brief Converts a text of the game to the code page of Windows. Letters that it does not have become question marks.
 * @param text The text.
 * @return The converted text.
 */
inline std::string ToNarrow(const std::wstring& text)
{
	// Without a length, the text ends at the first zero, which is counted too
	const int size = WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, nullptr, 0, nullptr, nullptr);
	std::string result(size, '\0');
	WideCharToMultiByte(CP_ACP, 0, text.c_str(), -1, result.data(), size, nullptr, nullptr);
	result.resize(std::max(size - 1, 0));
	return result;
}

// ToWide and ToNarrow use the code page of the computer. These two are for text that is always UTF-8, such as JSON files.

/**
 * @brief Converts a text from UTF-8.
 * @param text The text.
 * @return The converted text.
 */
inline std::wstring Utf8ToWString(const std::string& text)
{
	const auto length = static_cast<int>(text.length());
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
	const auto length = static_cast<int>(text.length());
	std::string result(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, nullptr, 0, nullptr, nullptr), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, result.data(), static_cast<int>(result.length()), nullptr, nullptr);
	return result;
}

/**
 * @brief Converts a text to the other of the two types.
 * @param text The text.
 * @return The converted text.
 */
template<typename TStr>
auto ToOtherString(TStr text)
    requires StringRestriction<TStr>
{
	if constexpr (std::is_same_v<TStr, std::string>)
	{
		return ToWide(text);
	}
	else
	{
		return ToNarrow(text);
	}
}

// The game was built with a compiler that did not know wchar_t yet, so its functions have unsigned short instead.

/**
 * @brief Converts a text of the game, without copying it.
 * @param text The text.
 * @return The same text.
 */
inline const wchar_t* ToWChar(const ushort* text)
{
	return reinterpret_cast<const wchar_t*>(text);
}

/**
 * @brief Converts a text of the game, without copying it.
 * @param text The text.
 * @return The same text.
 */
inline wchar_t* ToWChar(ushort* text)
{
	return reinterpret_cast<wchar_t*>(text);
}

/**
 * @brief Converts a text for the game, without copying it.
 * @param text The text.
 * @return The same text.
 */
inline const ushort* ToUShort(const wchar_t* text)
{
	return reinterpret_cast<const ushort*>(text);
}

/**
 * @brief Converts a text for the game, without copying it.
 * @param text The text.
 * @return The same text.
 */
inline ushort* ToUShort(wchar_t* text)
{
	return reinterpret_cast<ushort*>(text);
}

/**
 * @brief Converts a text of the game for std::format, which can't handle a null. Players.GetActiveCharacterName returns one for a client with no character
 * selected, which happens around connect and disconnect.
 * @param text The text, or null.
 * @return The same text, or "unknown".
 */
inline const wchar_t* ToWCharSafe(const ushort* text)
{
	return text ? ToWChar(text) : L"unknown";
}

/**
 * @brief Writes how many things there are, e.g. "1 ship" or "2 ships".
 * @param count How many.
 * @param thing What one of them is called.
 * @return The text.
 */
inline std::string CountOf(size_t count, std::string_view thing)
{
	return std::format("{} {}{}", count, thing, count == 1 ? "" : "s");
}

/**
 * @brief Joins several values into one text.
 * @param args The values.
 * @return The text.
 */
template<typename... Ts>
std::string Concatenate(Ts&&... args)
{
	std::ostringstream stream;
	(stream << ... << std::forward<Ts>(args));
	return stream.str();
}
