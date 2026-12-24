#pragma once
#include "Global.hpp"

// Finding and running the commands of the tables. How a command is written is in include/FLHook/Features/Commands.hpp.

using CommandList = std::vector<const Command*>;

struct FoundCommand
{
	const Command* command = nullptr;
	size_t nameLength = 0; // how much of the text is the name of the command
};

// The commands of FLHook itself. There is a table for each file in the folders Player and Admin

namespace PlayerCommands
{
	std::vector<Command> Settings();
	std::vector<Command> Ignore();
	std::vector<Command> Players();
	std::vector<Command> Mail();
	std::vector<Command> Server();
	std::vector<Command> Help();
} // namespace PlayerCommands

namespace AdminCommands
{
	std::vector<Command> Characters();
	std::vector<Command> Moderation();
	std::vector<Command> Movement();
	std::vector<Command> Messages();
	std::vector<Command> Players();
	std::vector<Command> Plugins();
	std::vector<Command> Server();
} // namespace AdminCommands

std::vector<Command> JoinTables(std::initializer_list<std::vector<Command>> tables);
const std::vector<Command>& GetCorePlayerCommands();
const std::vector<Command>& GetCoreAdminCommands();

// The commands of the plugins come first, so a plugin can replace a command of the core.

//! Without the commands that are switched off in the settings
CommandList GetPlayerCommands();
CommandList GetAdminCommands();
FoundCommand FindCommand(const CommandList& commands, const std::wstring& text);

//! Finds the commands that start with the first word of the text, e.g. "/bank deposit" and "/bank withdraw" for "/bank".
CommandList FindSubCommands(const CommandList& commands, const std::wstring& text);

//! Tells the admin about mistakes in the table itself.
void CheckCommands(const std::string& owner, const std::vector<Command>& commands, CCmds* admin);

//! Returns what is wrong with the arguments, or nothing if the command was run.
std::wstring RunCommand(const Command& command, const std::wstring& arguments, uint client, CCmds* admin, PlayerSearch search = PlayerSearch::Any);

//! Shows a player e.g. "/bank deposit" and "/bank withdraw" for "/bank". Returns false if no command starts like that.
bool ListSubCommands(ClientId client, const CommandList& allCommands, const std::wstring& text);

bool UserCmd_Process(ClientId client, const std::wstring& text);
void AdminCmd_Process(CCmds* admin, const std::wstring& text);
