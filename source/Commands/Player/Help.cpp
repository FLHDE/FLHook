#include "Commands/Commands.hpp"

#include <ranges>

/**
 * @brief The command /help: lists the commands, or shows what one of them does.
 * @param client The player.
 * @param pageOrCommand The number of the page, or the name of the command.
 */
static void UserCmdHelp(ClientId client, const std::optional<Text>& pageOrCommand)
{
	// The game shows 24 small lines at once: the title, these, how to go on, the command that the player has typed, and one more if a long line needs two
	constexpr uint commandsPerPage = 20;

	const auto allCommands = GetPlayerCommands();
	const std::wstring arg = ToLower(Trim<std::wstring>(pageOrCommand.value_or(Text {})));

	if (arg.find_first_not_of(L"0123456789") != std::wstring::npos)
	{
		const auto text = arg.starts_with(L'/') ? arg : L"/" + arg;
		if (const auto* command = FindCommand(allCommands, text).command)
		{
			PrintUserCmdText(client, command->Syntax());
			PrintUserCmdText(client, command->description);
			for (const auto& shortcut : command->names | std::views::drop(1))
				PrintUserCmdText(client, std::format(L"Shortcut: {}", shortcut));
			if (std::ranges::find(command->arguments, ArgumentInfo::Kind::Player, &ArgumentInfo::kind) != command->arguments.end())
				PrintUserCmdText(client, L"For a player, type the name, a part of it, the ID that /list shows, or target for the one that you have targeted.");
			if (command->names.front().find(L' ') == std::wstring::npos)
				ListSubCommands(client, allCommands, command->names.front());
		}
		else if (!ListSubCommands(client, allCommands, text))
			PrintUserCmdText(client, DescribeUnknownCommand(allCommands, text, L"Type /help to see all commands."));
		return;
	}

	// Sorted by name. If two commands share a name, only the first of them will ever run, so we don't list the other one.
	std::map<std::wstring, const Command*> commands;
	for (const auto* command : allCommands)
	{
		if (command->partOf.empty())
			commands.try_emplace(command->names.front(), command);
	}
	if (Hk::Message::GetNormalRecipient(client) == SpecialChatIds::UNIVERSE)
		commands.erase(L"/universe"); // it still works, but a message without a command goes to everyone too

	const uint pageCount = (commands.size() + commandsPerPage - 1) / commandsPerPage;
	const uint page = arg.empty() ? 1 : ToUInt(arg);
	if (page < 1 || page > pageCount)
	{
		PrintUserCmdText(client, std::format(L"There is no page {}. The last one is {}.", arg, pageCount));
		return;
	}

	PrintUserCmdText(client, std::format(L"Commands (page {} of {}):", page, pageCount));
	for (const auto* command : commands | std::views::values | std::views::drop((page - 1) * commandsPerPage) | std::views::take(commandsPerPage))
		PrintUserCmdText(client, command->Syntax());

	if (page < pageCount)
		PrintUserCmdText(client, std::format(L"Use /help {} for the next page, or /help <command> for details.", page + 1));
	else
		PrintUserCmdText(client, L"Use /help <command> for details.");
}

/** @brief The command /help: lists the commands, or explains one of them. */
std::vector<Command> PlayerCommands::Help()
{
	return {
	    PlayerCommand(
	        {L"/help", L"/h", L"/?"}, L"[page/command]", UserCmdHelp, L"Lists the available commands one page at a time, or shows what a command does."),
	};
}
