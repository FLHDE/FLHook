#pragma once
#include "Global.hpp"

// Finding and running the commands of the tables. How a command is written is in include/FLHook/Features/Commands.hpp.

using CommandTables = std::vector<const std::vector<Command>*>;

struct FoundCommand
{
	const Command* command = nullptr;
	size_t nameLength = 0; // how much of the text is the name of the command
};

extern const std::vector<Command> corePlayerCommands;
extern const std::vector<Command> coreAdminCommands;

// The tables of the plugins come first, so a plugin can replace a command of the core.
CommandTables GetPlayerCommands();
CommandTables GetAdminCommands();
FoundCommand FindCommand(const CommandTables& tables, const std::wstring& text);

//! Finds the commands that start with the first word of the text, e.g. "/bank deposit" and "/bank withdraw" for "/bank".
std::vector<const Command*> FindSubCommands(const CommandTables& tables, const std::wstring& text);

//! Tells the admin about mistakes in the table itself.
void CheckCommands(const std::string& owner, const std::vector<Command>& commands, CCmds* admin);

//! Returns what is wrong with the arguments, or nothing if the command was run.
std::wstring RunCommand(const Command& command, const std::wstring& arguments, uint client, CCmds* admin, PlayerSearch search = PlayerSearch::Any);

bool UserCmd_Process(ClientId client, const std::wstring& text);
void AdminCmd_Process(CCmds* admin, const std::wstring& text);
