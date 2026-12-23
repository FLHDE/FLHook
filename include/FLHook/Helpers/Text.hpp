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

inline int ToInt(const std::wstring& wscStr)
{
	return wcstol(wscStr.c_str(), nullptr, 10);
}

inline int64 ToInt64(const std::wstring& str)
{
	return str.empty() ? 0 : wcstoll(str.c_str(), nullptr, 10);
}

inline uint ToUInt(const std::wstring& wscStr)
{
	if (wscStr.find(L'-') != std::wstring::npos)
	{
		return 0;
	}
	return wcstoul(wscStr.c_str(), nullptr, 10);
}

//! Converts numeric value with a metric suffix to the full value, eg 10k translates to 10000.
//! Returns 0 for empty or negative values, and the highest possible value for anything too large.
inline uint MultiplyUIntBySuffix(const std::wstring& valueString)
{
	uint64 value = ToUInt(valueString);
	if (valueString.ends_with(L'k') || valueString.ends_with(L'K'))
		value *= 1'000;
	else if (valueString.ends_with(L'm') || valueString.ends_with(L'M'))
		value *= 1'000'000;

	return value > UINT_MAX ? UINT_MAX : static_cast<uint>(value);
}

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
Remove leading and trailing spaces from the std::string  ~FlakCommon by Motah.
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
				i++; // Extra percentage sign, escape it.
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
				j++; // skip "whitechar"

			i++;
			continue;
		}

		if (i == pos)
			result += line[j];
	}
	return result;
}

template<typename TString>
TString GetParamToEnd(const TString& line, typename TString::value_type splitChar, uint pos)
    requires StringRestriction<TString>
{
	for (uint i = 0, j = 0; (i <= pos) && (j < line.length()); j++)
	{
		if (line[j] == splitChar)
		{
			while (((j + 1) < line.length()) && (line[j + 1] == splitChar))
				j++; // skip "whitechar"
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

template<typename TString, typename TChar>
auto Split(const TString& input, const TChar& splitCharacter)
    requires StringRestriction<TString>
{
	return Split(input, TString(1, splitCharacter));
}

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

template<typename T>
std::wstring ToMoneyStr(T cash)
{
	std::wstringstream ss;
	ss.imbue(std::locale(""));
	ss << std::fixed << cash;
	return ss.str();
}

inline float ToFloat(const std::wstring& string)
{
	return wcstof(string.c_str(), nullptr);
}

inline std::wstring ToLower(std::wstring string)
{
	std::transform(string.begin(), string.end(), string.begin(), towlower);
	return string;
}

inline std::string ToLower(std::string string)
{
	std::transform(string.begin(), string.end(), string.begin(), tolower);
	return string;
}

inline std::wstring ViewToWString(const std::wstring& wstring)
{
	return {wstring.begin(), wstring.end()};
}

inline std::string ViewToString(const std::string_view& stringView)
{
	return {stringView.begin(), stringView.end()};
}

inline std::wstring stows(const std::string& text)
{
	int size = MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, nullptr, 0);
	auto wideText = new wchar_t[size];
	MultiByteToWideChar(CP_ACP, 0, text.c_str(), -1, wideText, size);
	std::wstring wscRet = wideText;
	delete[] wideText;
	return wscRet;
}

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

inline std::wstring Utf8ToWString(const std::string& text)
{
	const int length = static_cast<int>(text.length());
	std::wstring result(MultiByteToWideChar(CP_UTF8, 0, text.c_str(), length, nullptr, 0), L'\0');
	MultiByteToWideChar(CP_UTF8, 0, text.c_str(), length, result.data(), static_cast<int>(result.length()));
	return result;
}

inline std::string WStringToUtf8(const std::wstring& text)
{
	const int length = static_cast<int>(text.length());
	std::string result(WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, nullptr, 0, nullptr, nullptr), '\0');
	WideCharToMultiByte(CP_UTF8, 0, text.c_str(), length, result.data(), static_cast<int>(result.length()), nullptr, nullptr);
	return result;
}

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

inline const wchar_t* ToWChar(const ushort* val)
{
	return reinterpret_cast<const wchar_t*>(val);
}

inline wchar_t* ToWChar(ushort* val)
{
	return reinterpret_cast<wchar_t*>(val);
}

inline const ushort* ToUShort(const wchar_t* val)
{
	return reinterpret_cast<const ushort*>(val);
}

inline ushort* ToUShort(wchar_t* val)
{
	return reinterpret_cast<ushort*>(val);
}

// For std::format, which can't handle a null. Players.GetActiveCharacterName returns one for a client
// with no character selected, which happens around connect and disconnect.
inline const wchar_t* ToWCharSafe(const ushort* val)
{
	return val ? ToWChar(val) : L"unknown";
}

template<typename... Ts>
std::string cat(Ts&&... args)
{
	std::ostringstream oss;
	(oss << ... << std::forward<Ts>(args));
	return oss.str();
}
