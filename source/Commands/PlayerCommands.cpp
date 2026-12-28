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

/** @brief Shows a player e.g. "/bank deposit" and "/bank withdraw" for "/bank". */
bool ListSubCommands(ClientId client, const CommandList& allCommands, const std::wstring& text)
{
	const auto commands = FindSubCommands(allCommands, text);
	for (const auto* command : commands)
		PrintUserCmdText(client, std::format(L"{} - {}", command->Syntax(), command->description));

	return !commands.empty();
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
		if (const auto mistake = RunCommand(*command, text.substr(nameLength), client, nullptr); !mistake.empty())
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
