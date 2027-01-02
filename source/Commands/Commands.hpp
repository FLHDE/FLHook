#pragma once
#include "Global.hpp"

// Finding and running the commands of the tables. How a command is written is in include/FLHook/Features/Commands.hpp.

using CommandList = std::vector<const Command*>;

/** @brief A command that fits what was typed. */
struct FoundCommand
{
	const Command* command = nullptr;
	size_t nameLength = 0; // how much of the text is the name of the command
};

// The commands of FLHook itself. There is a table for each file in the folders Player and Admin

namespace PlayerCommands
{
	/**
	 * @brief The commands for the settings of a player.
	 * @return The commands.
	 */
	std::vector<Command> Settings();

	/**
	 * @brief The commands to ignore others.
	 * @return The commands.
	 */
	std::vector<Command> Ignore();

	/**
	 * @brief The commands about players.
	 * @return The commands.
	 */
	std::vector<Command> Players();

	/**
	 * @brief The commands for mail.
	 * @return The commands.
	 */
	std::vector<Command> Mail();

	/**
	 * @brief The commands about the server.
	 * @return The commands.
	 */
	std::vector<Command> Server();

	/**
	 * @brief The command /help: lists the commands, or explains one of them.
	 * @return The commands.
	 */
	std::vector<Command> Help();
} // namespace PlayerCommands

namespace AdminCommands
{
	/**
	 * @brief The commands about characters.
	 * @return The commands.
	 */
	std::vector<Command> Characters();

	/**
	 * @brief The commands to kick, ban and kill players, and to make them admins.
	 * @return The commands.
	 */
	std::vector<Command> Moderation();

	/**
	 * @brief The commands to move ships.
	 * @return The commands.
	 */
	std::vector<Command> Movement();

	/**
	 * @brief The commands to send messages.
	 * @return The commands.
	 */
	std::vector<Command> Messages();

	/**
	 * @brief The commands about players.
	 * @return The commands.
	 */
	std::vector<Command> Players();

	/**
	 * @brief The commands to load and unload plugins.
	 * @return The commands.
	 */
	std::vector<Command> Plugins();

	/**
	 * @brief The commands about the server.
	 * @return The commands.
	 */
	std::vector<Command> Server();
} // namespace AdminCommands

/**
 * @brief Makes one table out of several.
 * @param tables The tables.
 * @return All commands in them.
 */
std::vector<Command> JoinTables(std::initializer_list<std::vector<Command>> tables);

/**
 * @brief Finds the commands of FLHook itself for players.
 * @return The commands.
 */
const std::vector<Command>& GetCorePlayerCommands();

/**
 * @brief Finds the commands of FLHook itself for admins.
 * @return The commands.
 */
const std::vector<Command>& GetCoreAdminCommands();

// The commands of the plugins come first, so a plugin can replace a command of the core.

/**
 * @brief Finds all commands for players, without those that are switched off in the settings.
 * @return The commands.
 */
CommandList GetPlayerCommands();

/**
 * @brief Finds all commands for admins.
 * @return The commands.
 */
CommandList GetAdminCommands();

/**
 * @brief Finds the command that a text starts with.
 * @param commands The commands to choose from.
 * @param text What has been typed.
 * @return The command and the length of its name. The command is null if there is none.
 */
FoundCommand FindCommand(const CommandList& commands, const std::wstring& text);

/**
 * @brief Finds the commands that start with the first word of a text, e.g. "/bank deposit" and "/bank withdraw" for "/bank".
 * @param commands The commands to choose from.
 * @param text What has been typed.
 * @return The commands.
 */
CommandList FindSubCommands(const CommandList& commands, const std::wstring& text);

/**
 * @brief Finds the command that somebody probably means who has made a typing mistake.
 * @param commands The commands to choose from.
 * @param text What has been typed.
 * @return The command, or null if the text is not similar to any.
 */
const Command* FindSimilarCommand(const CommandList& commands, const std::wstring& text);

/**
 * @brief Writes that a command doesn't exist, and which one is similar.
 * @param commands The commands to choose from.
 * @param text What has been typed.
 * @param advice What to do if the text is not similar to any command.
 * @return The answer for whoever has typed it.
 */
std::wstring DescribeUnknownCommand(const CommandList& commands, const std::wstring& text, const std::wstring& advice);

/**
 * @brief Tells an admin about mistakes in a table of commands.
 * @param owner The name of the plugin that has the table.
 * @param commands The table.
 * @param admin Who gets to know about the mistakes.
 */
void CheckCommands(const std::string& owner, const std::vector<Command>& commands, CCmds* admin);

/**
 * @brief Reads the arguments of a command, and runs it if there is nothing wrong with them.
 * @param command The command.
 * @param arguments What has been typed after the name.
 * @param client Who has typed it, if it is a player.
 * @param admin Who has typed it, if it is an admin.
 * @param search What a word can be that stands for a player.
 * @return What is wrong, or an empty text.
 */
std::wstring RunCommand(const Command& command, const std::wstring& arguments, uint client, CCmds* admin, PlayerSearch search = PlayerSearch::Any);

/**
 * @brief Shows a player e.g. "/bank deposit" and "/bank withdraw" for "/bank". For "/bank depositt", it shows only the one that is similar.
 * @param client The player.
 * @param allCommands All commands for players.
 * @param text What has been typed.
 * @return False if no command starts like that.
 */
bool ListSubCommands(ClientId client, const CommandList& allCommands, const std::wstring& text);

/**
 * @brief Runs the command that a player has typed.
 * @param client The player.
 * @param text The whole line.
 * @return False if it is not a command, so that it is sent as chat.
 */
bool UserCmdProcess(ClientId client, const std::wstring& text);

/**
 * @brief Runs the command that an admin has typed.
 * @param admin Who has typed the command.
 * @param text The whole line, with or without a dot at the start.
 */
void AdminCmdProcess(CCmds* admin, const std::wstring& text);
