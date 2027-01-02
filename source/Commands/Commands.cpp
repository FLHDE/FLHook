#include "Commands/Commands.hpp"

#include <iterator>
#include <numeric>

/** @brief Makes one table out of several. */
std::vector<Command> JoinTables(std::initializer_list<std::vector<Command>> tables)
{
	std::vector<Command> all;
	for (const auto& table : tables)
		std::ranges::copy(table, std::back_inserter(all));
	return all;
}

/**
 * @brief Collects commands from all plugins and from FLHook itself.
 * @param table Which table of a plugin.
 * @param coreCommands The commands of FLHook.
 * @return The commands, those of the plugins first.
 */
static CommandList GetCommands(const std::vector<Command>* PluginData::* table, const std::vector<Command>& coreCommands)
{
	CommandList commands;
	const auto add = [&commands](const std::vector<Command>& more) {
		for (const auto& command : more)
			commands.push_back(&command);
	};

	for (const auto& plugin : PluginManager::GetRef())
	{
		if (const auto* more = (*plugin).*table)
			add(*more);
	}
	add(coreCommands);
	return commands;
}

/**
 * @brief Checks whether a command is switched off in the settings. "/bank" there stands for "/bank deposit" and "/bank withdraw".
 * @param command The command.
 * @return True if that is the case.
 */
static bool IsDisabled(const Command& command)
{
	const auto& name = command.partOf.empty() ? command.names.front() : command.partOf;
	return std::ranges::any_of(FLHookConfig::GetConst()->general.disabledCommands, [&](const std::wstring& entry) {
		const auto disabled = ToLower(entry.starts_with(L'/') ? entry : L"/" + entry);
		return name == disabled || name.starts_with(disabled + L" ") || std::ranges::find(command.names, disabled) != command.names.end();
	});
}

/** @brief Finds all commands for players, without those that are switched off in the settings. */
CommandList GetPlayerCommands()
{
	auto commands = GetCommands(&PluginData::commands, GetCorePlayerCommands());
	std::erase_if(commands, [](const Command* command) { return IsDisabled(*command); });
	return commands;
}

/** @brief Finds all commands for admins. */
CommandList GetAdminCommands()
{
	return GetCommands(&PluginData::adminCommands, GetCoreAdminCommands());
}

/**
 * @brief Finds how much of a text is the name of a command, not counting the number that some names end with.
 * @param name The name of a command.
 * @param text What has been typed, in lower case.
 * @return The number of characters, or 0 if the text is another command.
 */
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

/** @brief Finds the command that a text starts with. */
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

/** @brief Finds the commands that start with the first word of a text, e.g. "/bank deposit" and "/bank withdraw" for "/bank". */
CommandList FindSubCommands(const CommandList& commands, const std::wstring& text)
{
	const auto group = ToLower(text.substr(0, text.find(L' '))) + L' ';
	CommandList found;
	std::ranges::copy_if(commands, std::back_inserter(found), [&group](const Command* command) { return command->names.front().starts_with(group); });
	return found;
}

/**
 * @brief Finds the first words of a text.
 * @param text The text.
 * @param count How many words.
 * @return These words with one space between them, or all if there are fewer.
 */
static std::wstring GetFirstWords(const std::wstring& text, size_t count)
{
	std::wistringstream stream(text);
	std::wstring words;
	for (std::wstring word; count > 0 && stream >> word; count--)
		words += words.empty() ? word : L" " + word;
	return words;
}

/**
 * @brief Counts the words of the name of a command.
 * @param name The name.
 * @return The number of words.
 */
static size_t CountWords(const std::wstring& name)
{
	return std::ranges::count(name, L' ') + 1;
}

/**
 * @brief Counts the typing mistakes between two texts: letters that are missing, wrong or too much, and two that have changed places.
 * @param first One text.
 * @param second The other one.
 * @return The number of mistakes.
 */
static size_t CountMistakes(const std::wstring& first, const std::wstring& second)
{
	// A row has the number of mistakes between the start of the first text and each start of the second one
	std::vector<size_t> beforePrevious;
	std::vector<size_t> previous(second.size() + 1);
	std::iota(previous.begin(), previous.end(), size_t {0});
	for (size_t i = 1; i <= first.size(); i++)
	{
		std::vector<size_t> row(second.size() + 1, i);
		for (size_t j = 1; j <= second.size(); j++)
		{
			const size_t wrongLetter = first[i - 1] == second[j - 1] ? 0 : 1;
			row[j] = std::min({previous[j] + 1, row[j - 1] + 1, previous[j - 1] + wrongLetter});
			if (i > 1 && j > 1 && first[i - 1] == second[j - 2] && first[i - 2] == second[j - 1])
				row[j] = std::min(row[j], beforePrevious[j - 2] + 1);
		}
		beforePrevious = std::exchange(previous, std::move(row));
	}
	return previous.back();
}

/**
 * @brief Counts the typing mistakes in the name of a command.
 * @param name The name.
 * @param typed What has been typed instead.
 * @return The number of mistakes, or nothing if the text is too different. A short word with two mistakes could be anything.
 */
static std::optional<size_t> CountMistakesInName(const std::wstring& name, const std::wstring& typed)
{
	const size_t same = std::ranges::mismatch(name, typed).in1 - name.begin();
	size_t start = name.rfind(L' ', same) + 1; // of the first word with a mistake
	if (name[start] == L'/')
		start++;
	const size_t letters = std::min(name.find(L' ', start), name.size()) - start;
	if (letters < 3)
		return {};

	const size_t mistakes = CountMistakes(name, typed);
	return mistakes <= (letters < 6 ? 1U : 2U) ? std::optional(mistakes) : std::nullopt;
}

/** @brief Finds the command that somebody probably means who has made a typing mistake. */
const Command* FindSimilarCommand(const CommandList& commands, const std::wstring& text)
{
	const auto lowerText = ToLower(text);
	const Command* similar = nullptr;
	size_t fewestMistakes = 0;
	size_t longestName = 0;
	for (const auto* command : commands)
	{
		for (const auto& name : command->names)
		{
			if (name.find(L'<') != std::wstring::npos) // ends with a number
				continue;

			const auto mistakes = CountMistakesInName(name, GetFirstWords(lowerText, CountWords(name)));
			if (!mistakes || *mistakes == 0) // without a mistake, something else is wrong than the name
				continue;

			// "/engin change" is as similar to "/engine" as to "/engine change"
			if (!similar || *mistakes < fewestMistakes || (*mistakes == fewestMistakes && name.size() > longestName))
			{
				similar = command;
				fewestMistakes = *mistakes;
				longestName = name.size();
			}
		}
	}
	return similar;
}

/** @brief Writes that a command doesn't exist, and which one is similar. */
std::wstring DescribeUnknownCommand(const CommandList& commands, const std::wstring& text, const std::wstring& advice)
{
	if (const auto* similar = FindSimilarCommand(commands, text))
		return std::format(L"There is no command {}. Do you mean {}?", GetFirstWords(text, CountWords(similar->names.front())), similar->Syntax());

	// The first word of "/bank abc" is right
	return std::format(L"There is no command {}. {}", GetFirstWords(text, FindSubCommands(commands, text).empty() ? 1 : 2), advice);
}

/** @brief Tells an admin about mistakes in a table of commands. */
void CheckCommands(const std::string& owner, const std::vector<Command>& commands, CCmds* admin)
{
	for (const auto& command : commands)
	{
		const auto syntax = command.Syntax();
		if (static_cast<size_t>(std::ranges::count(syntax, L'<')) != command.required ||
		    static_cast<size_t>(std::ranges::count(syntax, L'[')) != command.maximum - command.required)
			admin->Fail(std::format("{}: The usage of '{}' does not match the arguments of its function.", owner, ToNarrow(syntax)));

		if (std::ranges::any_of(command.names, [](const std::wstring& name) { return name != ToLower(name); }))
			admin->Fail(std::format("{}: The name of '{}' has to be in lower case.", owner, ToNarrow(syntax)));
	}
}

/**
 * @brief Splits the arguments of a command into words. If the last argument is a text, the rest of the line is one word.
 * @param command The command.
 * @param text What has been typed after the name.
 * @return The words.
 */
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

/** @brief Reads the arguments of a command, and runs it if there is nothing wrong with them. */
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
			AddLog(LogType::Normal, LogLevel::Info, std::format("{}: {}", ToNarrow(command.names.front()), ToNarrow(Hk::Err::ErrGetText(missing.error()))));
			return Hk::Err::ErrGetText(missing.error());
		}
	}

	return input.mistake.empty() ? L"" : std::format(L"{} Usage: {}", input.mistake, command.Syntax());
}
