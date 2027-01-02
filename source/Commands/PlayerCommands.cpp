#include "Commands/Commands.hpp"

/** @brief Finds the commands of FLHook itself for players. */
const std::vector<Command>& GetCorePlayerCommands()
{
	static const auto commands = JoinTables({PlayerCommands::Settings(),
	    PlayerCommands::Ignore(),
	    PlayerCommands::Players(),
	    PlayerCommands::Mail(),
	    PlayerCommands::Server(),
	    PlayerCommands::Help()});
	return commands;
}

/** @brief Shows a player e.g. "/bank deposit" and "/bank withdraw" for "/bank". For "/bank depositt", it shows only the one that is similar. */
bool ListSubCommands(ClientId client, const CommandList& allCommands, const std::wstring& text)
{
	auto commands = FindSubCommands(allCommands, text);
	if (commands.empty())
		return false;

	if (Trim(text).find(L' ') != std::wstring::npos)
	{
		PrintUserCmdText(client, DescribeUnknownCommand(commands, text, L"These are the ones that exist:"));
		if (FindSimilarCommand(commands, text))
			return true;

		// "/engine" itself also belongs to "/engine change"
		if (const auto* command = FindCommand(allCommands, text).command)
			commands.insert(commands.begin(), command);
	}

	for (const auto* command : commands)
		PrintUserCmdText(client, std::format(L"{} - {}", command->Syntax(), command->description));
	return true;
}

/**
 * @brief Checks whether a player has probably mistyped another command of the same group. "/engine chance 7" is no mistake in the arguments of "/engine", which
 * has none, but in the name of "/engine change".
 * @param commands All commands for players.
 * @param command The command that was found, which did not accept its arguments.
 * @param text What has been typed.
 * @return True if that is the case.
 */
static bool IsOtherSubCommand(const CommandList& commands, const Command& command, const std::wstring& text)
{
	const auto subCommands = FindSubCommands(commands, text);
	if (subCommands.empty())
		return false;

	const bool isWholeGroup = command.names.front().find(L' ') == std::wstring::npos;
	return (isWholeGroup && command.maximum == 0) || FindSimilarCommand(subCommands, text);
}

/** @brief Runs the command that a player has typed. */
bool UserCmdProcess(ClientId client, const std::wstring& text)
{
	auto [pluginRet, pluginSkip] = CallPluginsBefore<bool>(HookedCall::FLHook__UserCommand__Process, client, text);
	if (pluginSkip)
		return pluginRet;

	const auto commands = GetPlayerCommands();
	const auto [command, nameLength] = FindCommand(commands, text);
	if (!command)
		return ListSubCommands(client, commands, text);

	std::wstring character = ToWChar(Players.GetActiveCharacterName(client));
	AddLog(LogType::UserLogCmds, LogLevel::Info, ToNarrow(std::format(L"{}: {}", character, text)));

	try
	{
		const auto mistake = RunCommand(*command, text.substr(nameLength), client, nullptr);
		if (!mistake.empty() && !(IsOtherSubCommand(commands, *command, text) && ListSubCommands(client, commands, text)))
			PrintUserCmdText(client, mistake);

		AddLog(LogType::UserLogCmds, LogLevel::Info, "finished");
	}
	catch (std::exception const& ex)
	{
		AddLog(LogType::UserLogCmds, LogLevel::Err, std::format("exception {}", ex.what()));
		PrintUserCmdText(client, L"This command did not work. Please tell an admin.");
	}

	return true;
}
