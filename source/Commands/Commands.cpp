#include "Commands/Commands.hpp"

#include <iterator>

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
