#include "Commands/Commands.hpp"

/**
 * @brief Checks whether an admin may use a command.
 * @param admin The admin.
 * @param command The command.
 * @return True if that is the case.
 */
static bool HasRight(const CCmds* admin, const Command& command)
{
	// RIGHT_SUPERADMIN is every right at once, so all the bits have to be there and not just one of them.
	return (admin->rights & command.right) == command.right;
}

/**
 * @brief The command help: lists the commands that an admin can use.
 * @param admin Who has typed the command.
 */
static void Help(CCmds* admin)
{
	CallPluginsBefore(HookedCall::FLHook__AdminCommand__Help, admin);

	for (const auto* command : GetAdminCommands())
	{
		if (HasRight(admin, *command) && !command->isOnlyForPrograms)
			admin->Print(ToNarrow(command->Syntax()));
	}

	CallPluginsAfter(HookedCall::FLHook__AdminCommand__Help, admin);

	admin->Ok();
}

/** @brief Finds the commands of FLHook itself for admins. */
const std::vector<Command>& GetCoreAdminCommands()
{
	static const auto commands = JoinTables({AdminCommands::Characters(),
	    AdminCommands::Moderation(),
	    AdminCommands::Movement(),
	    AdminCommands::Messages(),
	    AdminCommands::Players(),
	    AdminCommands::Plugins(),
	    AdminCommands::Server(),
	    {
	        AdminCommand(RIGHT_NOTHING, L"help", L"", Help, L"Lists the commands that you can use."),
	    }});
	return commands;
}

/** @brief Runs the command that an admin has typed. */
void AdminCmdProcess(CCmds* admin, const std::wstring& text)
{
	const auto end = std::min(text.find(L' '), text.size());
	auto name = text.substr(0, end);
	if (name.starts_with(L'.')) // as in the game
		name.erase(0, 1);

	// Programs can write "kick$ 5" for the player with the ID 5, and "kick& Bo" for a part of a name
	auto search = admin->IsProgram() ? PlayerSearch::Name : PlayerSearch::Any;
	if (name.ends_with(L'$') || name.ends_with(L'&'))
	{
		search = name.back() == L'$' ? PlayerSearch::Id : PlayerSearch::Any;
		name.pop_back();
	}

	auto commands = GetAdminCommands();
	const auto* command = FindCommand(commands, name).command;
	if (!command)
	{
		std::erase_if(commands, [admin](const Command* other) { return !HasRight(admin, *other) || other->isOnlyForPrograms; });
		admin->Fail(ToNarrow(DescribeUnknownCommand(commands, name, L"help lists all commands.")));
	}
	else if (!HasRight(admin, *command))
		admin->Fail("You don't have the right to use this command.");
	else if (const auto mistake = RunCommand(*command, text.substr(end), 0, admin, search); !mistake.empty())
		admin->Fail(ToNarrow(mistake));
}
