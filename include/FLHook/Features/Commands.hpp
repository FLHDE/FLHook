#pragma once

// The commands of players, e.g. "/bank deposit 5k", and of admins, e.g. ".setcash Bob 5k".
//
// A command is one line in a table that the plugin hands to PluginInfo::commands or PluginInfo::adminCommands:
//
//     void Deposit(ClientId client, Credits amount);
//
//     const std::vector commands = {
//         PlayerCommand(L"/bank deposit", L"<amount>", Deposit, L"Moves credits from this character to your bank."),
//     };
//
//     void SetCash(CCmds* admin, const CharacterName& player, Credits amount);
//
//     const std::vector adminCommands = {
//         AdminCommand(RIGHT_CASH, L"setcash", L"<charname> <amount>", SetCash, L"Sets how many credits a character has."),
//     };
//
// The arguments of the function decide what may be typed. FLHook reads them, and only calls the function if all of them are right. Otherwise it
// answers what is wrong, and shows the usage. The function can have arguments of these types:
//
//     std::wstring                      one word
//     Text                              the rest of the line, only as the last argument
//     uint, int, float                  a number
//     Credits                           an amount of credits, e.g. 5000, 5,000, 5k or 1.5m
//     bool                              "on" or "off"
//     an enum                           the name of one of its values, in upper or lower case
//     OnlinePlayer                      a player who is online: the name, a part of it if nobody else has that, or the ID that /list shows. "target" is
//                                       the player whose ship is targeted, and "me" is whoever typed the command
//     CharacterName                     the same, or the whole name of a character that is offline
//     Nickname<GameList::Systems>       the nickname of something of the game, e.g. of a system
//     BaseName                          the name or the nickname of a base, only as the last argument
//     std::optional of any of these     an argument that may be left out, only after those that may not
//
// The usage is what /help shows. It has <> around arguments that are needed, and [] around those that can be left out. FLHook reports it when the
// plugin is loaded if that does not match the function.
//
// The window of the server has a form for each admin command, made of the same types: it offers a list of all systems for Nickname<GameList::Systems>.
//
// If only the first word of commands like "/bank deposit" and "/bank withdraw" is typed, FLHook lists them.
//
// The admin of a server can switch off commands of players with the setting "disabledCommands", so plugins don't need settings for that.

#include <FLHook/Admin/AdminInterface.hpp>
#include <FLHook/Data/GameLists.hpp>
#include <FLHook/Export.hpp>
#include <FLHook/Helpers/Text.hpp>
#include <FLHook/Types.hpp>

#include <magic_enum/magic_enum.hpp>

#include <format>
#include <functional>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

struct Text : std::wstring
{
};

struct CharacterName : std::wstring
{
};

//! FLHook does not check whether it exists, because each command has its own answer for that.
template<GameList List>
struct Nickname : std::wstring
{
};

struct BaseName : Text
{
};

// So that these can be written with std::format like other texts
template<>
struct std::formatter<Text, wchar_t> : std::formatter<std::wstring, wchar_t>
{
};

template<>
struct std::formatter<CharacterName, wchar_t> : std::formatter<std::wstring, wchar_t>
{
};

template<>
struct std::formatter<BaseName, wchar_t> : std::formatter<std::wstring, wchar_t>
{
};

struct Credits
{
	uint value = 0;
	operator uint() const { return value; }
};

struct OnlinePlayer
{
	uint client = 0;
	std::wstring name;
};

//! What a word can be that stands for a player
enum class PlayerSearch
{
	Any,
	Name, // Programs on the admin socket must not get another player by mistake
	Id,
};

//! What someone typed after the name of a command.
struct CommandInput
{
	uint client = 0;        // who typed it, if it is a command for players
	CCmds* admin = nullptr; // who typed it, if it is a command for admins
	std::vector<std::wstring> words;
	PlayerSearch search = PlayerSearch::Any;
	bool canBeUndone = true; // Otherwise a part of a name is not enough for a player
	std::wstring mistake;    // what is wrong with it

	void Reject(const std::wstring& reason)
	{
		if (mistake.empty())
			mistake = reason;
	}
};

// Each of these reads one word of the input, or rejects the input. Plugins can add their own for other types.
DLL void ReadArgument(CommandInput& input, size_t index, std::wstring& value);
DLL void ReadArgument(CommandInput& input, size_t index, Text& value);
DLL void ReadArgument(CommandInput& input, size_t index, CharacterName& value);
DLL void ReadArgument(CommandInput& input, size_t index, uint& value);
DLL void ReadArgument(CommandInput& input, size_t index, int& value);
DLL void ReadArgument(CommandInput& input, size_t index, float& value);
DLL void ReadArgument(CommandInput& input, size_t index, Credits& value);
DLL void ReadArgument(CommandInput& input, size_t index, bool& value);
DLL void ReadArgument(CommandInput& input, size_t index, OnlinePlayer& value);

template<typename T>
    requires std::is_enum_v<T>
void ReadArgument(CommandInput& input, size_t index, T& value)
{
	const auto& word = input.words[index];
	if (const auto found = magic_enum::enum_cast<T>(wstos(word), magic_enum::case_insensitive))
	{
		value = *found;
		return;
	}

	std::wstring names;
	for (const auto name : magic_enum::enum_names<T>())
		names += (names.empty() ? L"" : L", ") + ToLower(stows(std::string(name)));
	input.Reject(std::format(L"'{}' is not one of these: {}.", word, names));
}

template<GameList List>
void ReadArgument(CommandInput& input, size_t index, Nickname<List>& value)
{
	ReadArgument(input, index, static_cast<std::wstring&>(value));
}

template<typename T>
void ReadArgument(CommandInput& input, size_t index, std::optional<T>& value)
{
	if (index < input.words.size())
		ReadArgument(input, index, value.emplace());
}

//! Describes an argument for the window of the server.
struct ArgumentInfo
{
	enum class Kind
	{
		Word,
		Text,
		Number,
		Credits,
		Switch, // "on" or "off"
		Choice, // one of the choices
		Player,
	};

	Kind kind = Kind::Word;
	bool isOptional = false;
	GameList list = GameList::None; // if it is a nickname
	std::vector<std::wstring> choices;
};

struct Command
{
	std::vector<std::wstring> names; // in lower case, first the one that /help shows. "/s<slot>" is "/s" and a number, which is the first argument
	std::wstring usage;
	std::wstring description;
	uint right = RIGHT_NOTHING;
	size_t required = 0;    // how many arguments it needs
	size_t maximum = 0;     // how many arguments it can have
	bool takesText = false; // whether the last argument is the rest of the line
	std::function<void(CommandInput&)> run;
	std::vector<ArgumentInfo> arguments;
	std::wstring partOf; // the command that it belongs to, if there is one
	bool canBeUndone = true;
	bool isOnlyInGame = false;
	bool isOnlyForPrograms = false;

	//! The first name and the usage, e.g. "/bank deposit <amount>".
	std::wstring Syntax() const { return usage.empty() ? names.front() : names.front() + L" " + usage; }
};

//! One name, or a list of the name and its shortcuts.
struct CommandNames
{
	std::vector<std::wstring> names;

	CommandNames(const wchar_t* name) : names {name} {}
	CommandNames(std::initializer_list<const wchar_t*> list) : names(list.begin(), list.end()) {}
};

template<typename T>
constexpr bool IsOptionalArgument = false;
template<typename T>
constexpr bool IsOptionalArgument<std::optional<T>> = true;
template<typename T>
constexpr bool IsTextArgument = std::is_base_of_v<Text, T>;
template<typename T>
constexpr bool IsTextArgument<std::optional<T>> = IsTextArgument<T>;
template<typename T>
constexpr auto ListOfArgument = GameList::None;
template<GameList List>
constexpr auto ListOfArgument<Nickname<List>> = List;
template<>
constexpr inline auto ListOfArgument<BaseName> = GameList::Bases;

template<typename T>
struct ArgumentWithout
{
	using Type = T;
};
template<typename T>
struct ArgumentWithout<std::optional<T>>
{
	using Type = T;
};

template<typename Argument>
ArgumentInfo DescribeArgument()
{
	using T = ArgumentWithout<Argument>::Type;
	using Kind = ArgumentInfo::Kind;

	ArgumentInfo info;
	info.isOptional = IsOptionalArgument<Argument>;
	info.list = ListOfArgument<T>;
	if constexpr (IsTextArgument<T>)
		info.kind = Kind::Text;
	else if constexpr (std::is_same_v<T, bool>)
		info.kind = Kind::Switch;
	else if constexpr (std::is_arithmetic_v<T>)
		info.kind = Kind::Number;
	else if constexpr (std::is_same_v<T, Credits>)
		info.kind = Kind::Credits;
	else if constexpr (std::is_same_v<T, CharacterName> || std::is_same_v<T, OnlinePlayer>)
		info.kind = Kind::Player;
	else if constexpr (std::is_enum_v<T>)
	{
		info.kind = Kind::Choice;
		for (const auto name : magic_enum::enum_names<T>())
			info.choices.push_back(ToLower(stows(std::string(name))));
	}
	return info;
}

template<typename... Args>
constexpr bool IsArgumentOrderValid()
{
	bool valid = true;
	bool afterOptional = false;
	bool afterText = false;
	(
	    [&] {
		    valid = valid && !afterText && (IsOptionalArgument<Args> || !afterOptional);
		    afterOptional = IsOptionalArgument<Args>;
		    afterText = IsTextArgument<Args>;
	    }(),
	    ...);
	return valid;
}

//! Used by PlayerCommand and AdminCommand. The function is called with the input, followed by the arguments.
template<typename... Args, typename Function>
Command CreateCommand(uint right, const CommandNames& names, const std::wstring& usage, const std::wstring& description, Function function)
{
	static_assert(IsArgumentOrderValid<Args...>(), "Text has to be the last argument, and optional arguments have to come after the others.");

	Command command {names.names, usage, description, right};
	command.required = (size_t {0} + ... + (IsOptionalArgument<Args> ? 0 : 1));
	command.maximum = sizeof...(Args);
	command.takesText = (false || ... || IsTextArgument<Args>);
	command.arguments = {DescribeArgument<Args>()...};
	command.run = [function](CommandInput& input) {
		std::tuple<Args...> arguments;
		std::apply(
		    [&](auto&... argument) {
			    [[maybe_unused]] size_t index = 0;
			    (ReadArgument(input, index++, argument), ...);
			    if (input.mistake.empty())
				    function(input, argument...);
		    },
		    arguments);
	};
	return command;
}

template<typename... Args>
Command PlayerCommand(const CommandNames& names, const std::wstring& usage, void (*function)(ClientId client, Args...), const std::wstring& description)
{
	return CreateCommand<std::decay_t<Args>...>(
	    RIGHT_NOTHING, names, usage, description, [function](const CommandInput& input, const auto&... arguments) { function(input.client, arguments...); });
}

template<typename... Args>
Command AdminCommand(uint right, const CommandNames& names, const std::wstring& usage, void (*function)(CCmds* admin, Args...), const std::wstring& description)
{
	return CreateCommand<std::decay_t<Args>...>(
	    right, names, usage, description, [function](const CommandInput& input, const auto&... arguments) { function(input.admin, arguments...); });
}

//! For a command that can't be undone. A part of a name is not enough for a player there, and the window of the server asks before it runs it.
inline Command CannotBeUndone(Command command)
{
	command.canBeUndone = false;
	return command;
}

//! For an admin command that needs the ship of the admin, so the window of the server does not offer it.
inline Command OnlyInGame(Command command)
{
	command.isOnlyInGame = true;
	return command;
}

//! For an admin command that only programs on the admin socket still need, so it is not offered to anyone else.
inline Command OnlyForPrograms(Command command)
{
	command.isOnlyForPrograms = true;
	return command;
}

//! For a variation of another command. /help only shows the other one, and both are switched off together.
inline Command PartOf(const std::wstring& name, Command command)
{
	command.partOf = name;
	return command;
}
