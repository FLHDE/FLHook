#include "Features/Commands.hpp"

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

void ReadArgument(CommandInput& input, size_t index, CharacterName& value)
{
	// The first word of an admin command is its name, so the arguments start at 1.
	value = CharacterName {input.admin ? input.admin->ArgCharname(static_cast<uint>(index) + 1) : input.words[index]};
	if (value.empty())
		input.Reject(L"You have not targeted a player.");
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

//! Returns false if this client has no character in the game, e.g. because it is in the character menu.
static bool FindOnlinePlayer(uint client, OnlinePlayer& player)
{
	const auto name = Hk::Client::GetCharacterNameByID(client);
	if (name.has_error() || Hk::Client::IsInCharSelectMenu(client))
		return false;

	player.client = client;
	player.name = name.value();
	return true;
}

void ReadArgument(CommandInput& input, size_t index, OnlinePlayer& value)
{
	const auto& name = input.words[index];
	if (const auto client = Hk::Client::GetClientIdFromCharName(name); client.has_error() || !FindOnlinePlayer(client.value(), value))
		input.Reject(std::format(L"{} is not online.", name));
}

void ReadArgument(CommandInput& input, size_t index, OnlinePlayerById& value)
{
	uint client = 0;
	ReadArgument(input, index, client);
	if (!FindOnlinePlayer(client, value))
		input.Reject(std::format(L"There is no player with the ID {}.", client));
}

///////////////////////////////////////////////////////////////////////////////////////////////////////////////
// Tables
///////////////////////////////////////////////////////////////////////////////////////////////////////////////

CommandTables GetPlayerCommands()
{
	CommandTables tables;
	for (const auto& plugin : PluginManager::ir())
	{
		if (plugin->commands)
			tables.push_back(plugin->commands);
	}
	tables.push_back(&corePlayerCommands);
	return tables;
}

CommandTables GetAdminCommands()
{
	CommandTables tables;
	for (const auto& plugin : PluginManager::ir())
	{
		if (plugin->adminCommands)
			tables.push_back(plugin->adminCommands);
	}
	tables.push_back(&coreAdminCommands);
	return tables;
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

FoundCommand FindCommand(const CommandTables& tables, const std::wstring& text)
{
	const auto lowerText = ToLower(text);

	// The longest name wins, so "/maildel all" is not taken for "/maildel".
	FoundCommand found;
	for (const auto* table : tables)
	{
		for (const auto& command : *table)
		{
			for (const auto& name : command.names)
			{
				if (const auto length = GetNameLength(name, lowerText); length > found.nameLength)
					found = {&command, length};
			}
		}
	}
	return found;
}

std::vector<const Command*> FindSubCommands(const CommandTables& tables, const std::wstring& text)
{
	const auto group = ToLower(text.substr(0, text.find(L' '))) + L' ';

	std::vector<const Command*> commands;
	for (const auto* table : tables)
	{
		for (const auto& command : *table)
		{
			if (command.names.front().starts_with(group))
				commands.push_back(&command);
		}
	}
	return commands;
}

void CheckCommands(const std::string& owner, const std::vector<Command>& commands, CCmds* admin)
{
	for (const auto& command : commands)
	{
		const auto syntax = command.Syntax();
		if (static_cast<size_t>(std::ranges::count(syntax, L'<')) != command.required ||
		    static_cast<size_t>(std::ranges::count(syntax, L'[')) != command.maximum - command.required)
			admin->Print(std::format("ERR {}: the usage of '{}' does not match the arguments of its function", owner, wstos(syntax)));

		if (std::ranges::any_of(command.names, [](const std::wstring& name) { return name != ToLower(name); }))
			admin->Print(std::format("ERR {}: the name of '{}' has to be in lower case", owner, wstos(syntax)));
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

std::wstring RunCommand(const Command& command, const std::wstring& arguments, uint client, CCmds* admin)
{
	CommandInput input {client, admin, SplitIntoWords(command, arguments)};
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
