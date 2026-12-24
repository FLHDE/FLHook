#include "Features/Commands.hpp"

#include <ranges>

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Arguments
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static bool IsNumber(const std::wstring& word)
{
	return !word.empty() && std::ranges::all_of(word, [](const wchar_t c) { return c >= L'0' && c <= L'9'; });
}

//! Removes the commas from e.g. "1,500,000". Returns nothing if they do not separate groups of three digits, because "1,5" can be meant as 1.5.
static std::optional<std::wstring> RemoveThousandsSeparators(const std::wstring& word)
{
	const auto comma = word.find(L',');
	if (comma == std::wstring::npos)
		return word;

	if (comma == 0 || comma > 3)
		return std::nullopt;

	std::wstring result = word.substr(0, comma);
	for (size_t i = comma; i < word.size(); i += 4)
	{
		const auto group = word.substr(i + 1, 3);
		if (word[i] != L',' || group.size() != 3 || !IsNumber(group))
			return std::nullopt;
		result += group;
	}
	return result;
}

void ReadArgument(CommandInput& input, size_t index, std::wstring& value)
{
	value = input.words[index];
}

void ReadArgument(CommandInput& input, size_t index, Text& value)
{
	value = Text {input.words[index]};
}

void ReadArgument(CommandInput& input, size_t index, uint& value)
{
	const auto& word = input.words[index];
	const auto number = wcstoull(word.c_str(), nullptr, 10);
	if (!IsNumber(word) || number > UINT_MAX)
		input.Reject(std::format(L"'{}' is not a number.", word));

	value = static_cast<uint>(number);
}

void ReadArgument(CommandInput& input, size_t index, int& value)
{
	const auto& word = input.words[index];
	const auto number = wcstoll(word.c_str(), nullptr, 10);
	if (!IsNumber(word.starts_with(L'-') ? word.substr(1) : word) || number < INT_MIN || number > INT_MAX)
		input.Reject(std::format(L"'{}' is not a number.", word));

	value = static_cast<int>(number);
}

void ReadArgument(CommandInput& input, size_t index, float& value)
{
	const auto& word = input.words[index];
	wchar_t* end = nullptr;
	value = wcstof(word.c_str(), &end);
	if (*end || !std::isfinite(value))
		input.Reject(std::format(L"'{}' is not a number.", word));
}

void ReadArgument(CommandInput& input, size_t index, Credits& value)
{
	const auto& word = input.words[index];
	const auto suffix = word.back();
	double factor = 1;
	if (suffix == L'k' || suffix == L'K')
		factor = 1'000;
	else if (suffix == L'm' || suffix == L'M')
		factor = 1'000'000;

	const auto digits = RemoveThousandsSeparators(factor > 1 ? word.substr(0, word.size() - 1) : word);
	if (digits && !digits->empty() && digits->front() != L'.' && digits->find_first_not_of(L"0123456789.") == std::wstring::npos)
	{
		wchar_t* end = nullptr;
		const double amount = wcstod(digits->c_str(), &end) * factor;

		// Nobody can have half a credit. The multiplication is not exact, though, so 1.1m is not exactly 1,100,000.
		if (const double rounded = std::round(amount); !*end && rounded <= UINT_MAX && std::abs(amount - rounded) < 0.001)
		{
			value.value = static_cast<uint>(rounded);
			return;
		}
	}

	input.Reject(std::format(L"'{}' is not an amount of credits.", word));
}

void ReadArgument(CommandInput& input, size_t index, bool& value)
{
	const auto word = ToLower(input.words[index]);
	value = word == L"on";
	if (!value && word != L"off")
		input.Reject(std::format(L"'{}' is not on or off.", input.words[index]));
}

//! Returns nothing if this client has no character in the game, e.g. because it is in the character menu.
static std::optional<OnlinePlayer> GetOnlinePlayer(uint client)
{
	const auto name = Hk::Client::GetCharacterNameByID(client);
	if (name.has_error() || Hk::Client::IsInCharSelectMenu(client))
		return std::nullopt;

	return OnlinePlayer {client, name.value()};
}

//! The players who are online and fit a word
struct Matches
{
	std::optional<OnlinePlayer> withName;
	std::optional<OnlinePlayer> withId;
	std::vector<OnlinePlayer> withPart; // who have it somewhere in their name
};

static Matches FindMatches(const std::wstring& word, PlayerSearch search)
{
	Matches matches;
	PlayerData* data = nullptr;
	while ((data = Players.traverse_active(data)))
	{
		const auto player = GetOnlinePlayer(data->iOnlineId);
		if (!player)
			continue;

		const auto name = ToLower(player->name);
		if (search != PlayerSearch::Id && name == word)
			matches.withName = player;
		if (search != PlayerSearch::Name && std::to_wstring(player->client) == word)
			matches.withId = player;
		if (search == PlayerSearch::Any && !IsNumber(word) && name.find(word) != std::wstring::npos)
			matches.withPart.push_back(*player);
	}
	return matches;
}

//! For "me" and "target", which are never taken for a name. Otherwise somebody with such a name would get what is not meant for them.
static std::optional<OnlinePlayer> ReadMeOrTarget(CommandInput& input, const std::wstring& word)
{
	const uint client = input.admin ? Hk::Client::GetClientIdFromCharName(input.admin->GetAdminName()).value_or(0) : input.client;
	if (word == L"me")
		return GetOnlinePlayer(client);

	const auto target = Hk::Player::GetTargetClientID(client);
	const auto player = target ? GetOnlinePlayer(target.value()) : std::nullopt;
	if (!player)
		input.Reject(L"You have not targeted a player.");
	return player;
}

//! Returns nothing if no player who is online fits the word, or if it is not clear which one is meant. Only then, the input is rejected.
static std::optional<OnlinePlayer> FindOnlinePlayer(CommandInput& input, const std::wstring& typedWord)
{
	const auto word = ToLower(typedWord);
	const bool isInGame = !input.admin || input.admin->IsPlayer();
	if (isInGame && input.search == PlayerSearch::Any && (word == L"me" || word == L"target"))
		return ReadMeOrTarget(input, word);

	const auto [withName, withId, withPart] = FindMatches(word, input.search);
	const bool isName = input.search == PlayerSearch::Any && Hk::Client::GetAccountByCharName(typedWord);
	if (isName && withId && !(withName && withName->client == withId->client))
	{
		// Players can have a number as their name, so guessing could give somebody the credits that are meant for another
		input.Reject(std::format(L"{} is the name of one player and the ID of another. Type {} for the one with the ID{}.",
		    word,
		    withId->name,
		    withName ? std::format(L", or {} for the one with the name", withName->client) : L""));
		return std::nullopt;
	}

	if (withName || withId)
		return withName ? withName : withId;
	if (isName || withPart.empty()) // the player with this name is offline
		return std::nullopt;
	if (withPart.size() == 1 && input.canBeUndone)
		return withPart.front();

	std::wstring names;
	for (const auto& player : withPart | std::views::take(5))
		names += std::format(L"{}{} ({})", names.empty() ? L"" : L", ", player.name, player.client);
	if (withPart.size() == 1)
		input.Reject(std::format(L"{} is not online. Do you mean {}?", typedWord, names));
	else
		input.Reject(std::format(L"Several players have {} in their name: {}{}", typedWord, names, withPart.size() > 5 ? L", ..." : L"."));
	return std::nullopt;
}

static void RejectAsOffline(CommandInput& input, const std::wstring& word)
{
	input.Reject(IsNumber(word) ? std::format(L"There is no player with the ID {}.", word) : std::format(L"{} is not online.", word));
}

void ReadArgument(CommandInput& input, size_t index, OnlinePlayer& value)
{
	const auto& word = input.words[index];
	if (const auto player = FindOnlinePlayer(input, word))
		value = *player;
	else
		RejectAsOffline(input, word);
}

void ReadArgument(CommandInput& input, size_t index, CharacterName& value)
{
	const auto& word = input.words[index];
	const auto player = FindOnlinePlayer(input, word);
	value = CharacterName {player ? player->name : word};
	if (!player && input.search == PlayerSearch::Id)
		RejectAsOffline(input, word);

	// The word can also be an ID or a part of the name, so admins see whom it is about
	if (player && input.admin && !input.admin->IsProgram() && ToLower(word) != ToLower(player->name))
		input.admin->DoPrint(std::format("Player: {}", wstos(player->name)));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Tables
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static CommandList GetCommands(const std::vector<Command>* PluginData::* table, const std::vector<Command>& coreCommands)
{
	CommandList commands;
	const auto add = [&commands](const std::vector<Command>& more) {
		for (const auto& command : more)
			commands.push_back(&command);
	};

	for (const auto& plugin : PluginManager::ir())
	{
		if (const auto* more = (*plugin).*table)
			add(*more);
	}
	add(coreCommands);
	return commands;
}

//! Whether it is in the list of the settings. "/bank" there stands for "/bank deposit" and "/bank withdraw".
static bool IsDisabled(const Command& command)
{
	const auto& name = command.partOf.empty() ? command.names.front() : command.partOf;
	return std::ranges::any_of(FLHookConfig::c()->general.disabledCommands, [&](const std::wstring& entry) {
		const auto disabled = ToLower(entry.starts_with(L'/') ? entry : L"/" + entry);
		return name == disabled || name.starts_with(disabled + L" ") || std::ranges::find(command.names, disabled) != command.names.end();
	});
}

CommandList GetPlayerCommands()
{
	auto commands = GetCommands(&PluginData::commands, corePlayerCommands);
	std::erase_if(commands, [](const Command* command) { return IsDisabled(*command); });
	return commands;
}

CommandList GetAdminCommands()
{
	return GetCommands(&PluginData::adminCommands, coreAdminCommands);
}

//! Returns how much of the text is the name, not counting the number that some names end with, or 0 if the text is another command.
static size_t GetNameLength(const std::wstring& name, const std::wstring& text)
{
	const auto length = std::min(name.find(L'<'), name.size());
	if (text.compare(0, length, name, 0, length) != 0)
		return 0;

	auto end = length;
	if (length < name.size())
	{
		end = std::min(text.find_first_not_of(L"0123456789", length), text.size());
		if (end == length)
			return 0;
	}

	return end == text.size() || text[end] == L' ' ? length : 0;
}

FoundCommand FindCommand(const CommandList& commands, const std::wstring& text)
{
	const auto lowerText = ToLower(text);

	// The longest name wins, so "/mail delete all" is not taken for "/mail delete".
	FoundCommand found;
	for (const auto* command : commands)
	{
		for (const auto& name : command->names)
		{
			if (const auto length = GetNameLength(name, lowerText); length > found.nameLength)
				found = {command, length};
		}
	}
	return found;
}

CommandList FindSubCommands(const CommandList& commands, const std::wstring& text)
{
	const auto group = ToLower(text.substr(0, text.find(L' '))) + L' ';
	CommandList found;
	std::ranges::copy_if(commands, std::back_inserter(found), [&group](const Command* command) { return command->names.front().starts_with(group); });
	return found;
}

void CheckCommands(const std::string& owner, const std::vector<Command>& commands, CCmds* admin)
{
	for (const auto& command : commands)
	{
		const auto syntax = command.Syntax();
		if (static_cast<size_t>(std::ranges::count(syntax, L'<')) != command.required ||
		    static_cast<size_t>(std::ranges::count(syntax, L'[')) != command.maximum - command.required)
			admin->Fail(std::format("{}: The usage of '{}' does not match the arguments of its function.", owner, wstos(syntax)));

		if (std::ranges::any_of(command.names, [](const std::wstring& name) { return name != ToLower(name); }))
			admin->Fail(std::format("{}: The name of '{}' has to be in lower case.", owner, wstos(syntax)));
	}
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Running a command
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

static std::vector<std::wstring> SplitIntoWords(const Command& command, const std::wstring& text)
{
	std::vector<std::wstring> words;
	auto start = text.find_first_not_of(L' ');
	while (start != std::wstring::npos)
	{
		if (command.takesText && words.size() + 1 == command.maximum)
		{
			words.push_back(text.substr(start));
			break;
		}

		const auto end = std::min(text.find(L' ', start), text.size());
		words.push_back(text.substr(start, end - start));
		start = text.find_first_not_of(L' ', end);
	}
	return words;
}

std::wstring RunCommand(const Command& command, const std::wstring& arguments, uint client, CCmds* admin, PlayerSearch search)
{
	CommandInput input {client, admin, SplitIntoWords(command, arguments), search, command.canBeUndone};
	if (input.words.size() < command.required)
		input.Reject(L"Something is missing.");
	else if (input.words.size() > command.maximum)
		input.Reject(L"That is too much.");
	else
	{
		try
		{
			command.run(input);
		}
		catch (const cpp::bad_result_access<Error>& missing)
		{
			// The command needs something that is not there, for example the ship of a player who is on a base
			AddLog(LogType::Normal, LogLevel::Info, std::format("{}: {}", wstos(command.names.front()), wstos(Hk::Err::ErrGetText(missing.error()))));
			return Hk::Err::ErrGetText(missing.error());
		}
	}

	return input.mistake.empty() ? L"" : std::format(L"{} Usage: {}", input.mistake, command.Syntax());
}
