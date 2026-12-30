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
//     Rights                            what an admin may do, e.g. "cash,kickban", only as the last argument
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

/** @brief The rest of the line, which can have spaces. */
struct Text : std::wstring
{
};

/** @brief The name of a character that exists, whether it is online or not. */
struct CharacterName : std::wstring
{
};

/** @brief The nickname of something in the game. FLHook does not check whether it exists, because each command has its own answer for that. */
template<GameList List>
struct Nickname : std::wstring
{
};

/** @brief The name of a base, or a part of it. */
struct BaseName : Text
{
};

/** @brief What an admin may do: the names of one or more rights, with commas between them. */
struct Rights : Text
{
};

/** @brief Lets std::format write it like any other text. */
template<>
struct std::formatter<Text, wchar_t> : std::formatter<std::wstring, wchar_t>
{
};

/** @brief Lets std::format write it like any other text. */
template<>
struct std::formatter<CharacterName, wchar_t> : std::formatter<std::wstring, wchar_t>
{
};

/** @brief Lets std::format write it like any other text. */
template<>
struct std::formatter<BaseName, wchar_t> : std::formatter<std::wstring, wchar_t>
{
};

/** @brief A number of credits. It can be written as 5k or 1.5m. */
struct Credits
{
	uint value = 0;

	/** @brief Lets it be used like any other number. */
	operator uint() const { return value; }
};

/** @brief A player who is on the server. */
struct OnlinePlayer
{
	uint client = 0;
	std::wstring name;
};

/** @brief What a word can be that stands for a player. */
enum class PlayerSearch
{
	Any,
	Name, // Programs on the admin socket must not get another player by mistake
	Id,
};

/** @brief What someone typed after the name of a command. */
struct CommandInput
{
	uint client = 0;        // who typed it, if it is a command for players
	CCmds* admin = nullptr; // who typed it, if it is a command for admins
	std::vector<std::wstring> words;
	PlayerSearch search = PlayerSearch::Any;
	bool canBeUndone = true; // Otherwise a part of a name is not enough for a player
	std::wstring mistake;    // what is wrong with it

	/**
	 * @brief Refuses a command. If there are several reasons, only the first one is shown.
	 * @param reason What is wrong with it.
	 */
	void Reject(const std::wstring& reason)
	{
		if (mistake.empty())
			mistake = reason;
	}
};

/**
 * @brief Reads one word of the input, or rejects the input. Plugins can add more of these functions for other types.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives what has been read.
 */
DLL void ReadArgument(CommandInput& input, size_t index, std::wstring& value);

/**
 * @brief Reads the rest of the line.
 * @param input What has been typed, and by whom.
 * @param index The number of the first word.
 * @param value Receives the rest of the line.
 */
DLL void ReadArgument(CommandInput& input, size_t index, Text& value);

/**
 * @brief Reads what an admin may do.
 * @param input What has been typed, and by whom.
 * @param index The number of the first word.
 * @param value Receives the names of the rights in lower case, with commas between them.
 */
DLL void ReadArgument(CommandInput& input, size_t index, Rights& value);

/**
 * @brief Reads the name of a character, who does not have to be online.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the name.
 */
DLL void ReadArgument(CommandInput& input, size_t index, CharacterName& value);

/**
 * @brief Reads a whole number.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the number.
 */
DLL void ReadArgument(CommandInput& input, size_t index, uint& value);

/**
 * @brief Reads a whole number, which can be negative.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the number.
 */
DLL void ReadArgument(CommandInput& input, size_t index, int& value);

/**
 * @brief Reads a number.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the number.
 */
DLL void ReadArgument(CommandInput& input, size_t index, float& value);

/**
 * @brief Reads an amount of credits, e.g. 5000, 5,000, 5k or 1.5m.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the amount.
 */
DLL void ReadArgument(CommandInput& input, size_t index, Credits& value);

/**
 * @brief Reads "on" or "off".
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives whether it is on.
 */
DLL void ReadArgument(CommandInput& input, size_t index, bool& value);

/**
 * @brief Finds a player who is online.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the player.
 */
DLL void ReadArgument(CommandInput& input, size_t index, OnlinePlayer& value);

/**
 * @brief Reads the name of one of the values of an enum, in upper or lower case.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the value.
 */
template<typename T>
    requires std::is_enum_v<T>
void ReadArgument(CommandInput& input, size_t index, T& value)
{
	const auto& word = input.words[index];
	if (const auto found = magic_enum::enum_cast<T>(ToNarrow(word), magic_enum::case_insensitive))
	{
		value = *found;
		return;
	}

	std::wstring names;
	for (const auto name : magic_enum::enum_names<T>())
		names += (names.empty() ? L"" : L", ") + ToLower(ToWide(std::string(name)));
	input.Reject(std::format(L"'{}' is not one of these: {}.", word, names));
}

/**
 * @brief Reads the nickname of something of the game.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives the nickname.
 */
template<GameList List>
void ReadArgument(CommandInput& input, size_t index, Nickname<List>& value)
{
	ReadArgument(input, index, static_cast<std::wstring&>(value));
}

/**
 * @brief Reads an argument that can be left out.
 * @param input What has been typed, and by whom.
 * @param index The number of the word.
 * @param value Receives what has been read, or stays empty if the word is missing.
 */
template<typename T>
void ReadArgument(CommandInput& input, size_t index, std::optional<T>& value)
{
	if (index < input.words.size())
		ReadArgument(input, index, value.emplace());
}

/** @brief Describes an argument for the window of the server. */
struct ArgumentInfo
{
	/** @brief What can be typed. */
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
	GameList list = GameList::None;    // if it is a nickname
	std::vector<std::wstring> choices; // for a text, these are only suggestions
};

/** @brief A command for players or admins. */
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

	/**
	 * @brief How the command has to be typed.
	 * @return The first name and the usage, e.g. "/bank deposit <amount>".
	 */
	std::wstring Syntax() const { return usage.empty() ? names.front() : names.front() + L" " + usage; }
};

/** @brief One name, or a list of the name and its shortcuts. */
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

/** @brief The type of an argument without std::optional. */
template<typename T>
struct ArgumentWithout
{
	using Type = T;
};

/** @brief The type of an argument without std::optional. */
template<typename T>
struct ArgumentWithout<std::optional<T>>
{
	using Type = T;
};

/**
 * @brief Describes one argument of a command, for the window of the server.
 * @return The description.
 */
template<typename Argument>
ArgumentInfo DescribeArgument()
{
	using T = ArgumentWithout<Argument>::Type;
	using Kind = ArgumentInfo::Kind;

	ArgumentInfo info;
	info.isOptional = IsOptionalArgument<Argument>;
	info.list = ListOfArgument<T>;
	if constexpr (std::is_same_v<T, Rights>)
	{
		info.choices = GetRightNames();
		info.choices.insert(info.choices.begin() + 1, L"kickban,msg,other"); // what the guide recommends for a moderator
	}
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
			info.choices.push_back(ToLower(ToWide(std::string(name))));
	}
	return info;
}

/**
 * @brief Checks whether the arguments of a command can be told apart: text has to be the last one, and optional ones have to come after the others.
 * @return True if that is the case.
 */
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

/**
 * @brief Creates a command. Use PlayerCommand or AdminCommand instead.
 * @param right What an admin has to be allowed to do.
 * @param names The name of the command, and other names for it if there are any.
 * @param usage The arguments, e.g. "<charname> <amount>".
 * @param description What the command does, for /help.
 * @param function Gets the input, followed by the arguments.
 * @return The command.
 */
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

/**
 * @brief Creates a command for players.
 * @param names The name of the command, and other names for it if there are any.
 * @param usage The arguments, e.g. "<charname> <amount>".
 * @param function The function that is called.
 * @param description What the command does, for /help.
 * @return The command.
 */
template<typename... Args>
Command PlayerCommand(const CommandNames& names, const std::wstring& usage, void (*function)(ClientId client, Args...), const std::wstring& description)
{
	return CreateCommand<std::decay_t<Args>...>(
	    RIGHT_NOTHING, names, usage, description, [function](const CommandInput& input, const auto&... arguments) { function(input.client, arguments...); });
}

/**
 * @brief Creates a command for admins.
 * @param right What an admin has to be allowed to do.
 * @param names The name of the command, and other names for it if there are any.
 * @param usage The arguments, e.g. "<charname> <amount>".
 * @param function The function that is called.
 * @param description What the command does, for the help.
 * @return The command.
 */
template<typename... Args>
Command AdminCommand(uint right, const CommandNames& names, const std::wstring& usage, void (*function)(CCmds* admin, Args...), const std::wstring& description)
{
	return CreateCommand<std::decay_t<Args>...>(
	    right, names, usage, description, [function](const CommandInput& input, const auto&... arguments) { function(input.admin, arguments...); });
}

/**
 * @brief For a command that can't be undone. A part of a name is not enough for a player there, and the window of the server asks before it runs it.
 * @param command The command.
 * @return The changed command.
 */
inline Command CannotBeUndone(Command command)
{
	command.canBeUndone = false;
	return command;
}

/**
 * @brief For an admin command that needs the ship of the admin, so the window of the server does not offer it.
 * @param command The command.
 * @return The changed command.
 */
inline Command OnlyInGame(Command command)
{
	command.isOnlyInGame = true;
	return command;
}

/**
 * @brief For an admin command that only programs on the admin socket still need, so it is not offered to anyone else.
 * @param command The command.
 * @return The changed command.
 */
inline Command OnlyForPrograms(Command command)
{
	command.isOnlyForPrograms = true;
	return command;
}

/**
 * @brief For a variation of another command. /help only shows the other one, and both are switched off together.
 * @param name The name of the other command.
 * @param command The command.
 * @return The changed command.
 */
inline Command PartOf(const std::wstring& name, Command command)
{
	command.partOf = name;
	return command;
}
