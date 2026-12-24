#include "Commands/Commands.hpp"

/**
 * @brief The command msg: sends a message to a player.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param text The text.
 */
static void Msg(CCmds* admin, const CharacterName& player, const Text& text)
{
	admin->Answer(Hk::Message::Msg(player, text));
}

/**
 * @brief The command msgs: sends a message to everyone in a system.
 * @param admin Who has typed the command.
 * @param system The system.
 * @param text The text.
 */
static void MsgS(CCmds* admin, const Nickname<GameList::Systems>& system, const Text& text)
{
	admin->Answer(Hk::Message::MsgS(system, text));
}

/**
 * @brief The command msgu: sends a message to everyone on the server.
 * @param admin Who has typed the command.
 * @param text The text.
 */
static void MsgU(CCmds* admin, const Text& text)
{
	admin->Answer(Hk::Message::MsgU(text));
}

/**
 * @brief The command fmsg: sends a message with a format to a player.
 * @param admin Who has typed the command.
 * @param player The name of the character.
 * @param xml The message in the XML format of the game.
 */
static void FMsg(CCmds* admin, const CharacterName& player, const Text& xml)
{
	admin->Answer(Hk::Message::FMsg(player, xml));
}

/**
 * @brief The command fmsgs: sends a message with a format to everyone in a system.
 * @param admin Who has typed the command.
 * @param system The system.
 * @param xml The message in the XML format of the game.
 */
static void FMsgS(CCmds* admin, const Nickname<GameList::Systems>& system, const Text& xml)
{
	uint systemId = 0;
	pub::GetSystemID(systemId, wstos(system).c_str());
	if (!systemId)
	{
		admin->PrintError(Error::InvalidSystem);
		return;
	}

	admin->Answer(Hk::Message::FMsgS(systemId, xml));
}

/**
 * @brief The command fmsgu: sends a message with a format to everyone on the server.
 * @param admin Who has typed the command.
 * @param xml The message in the XML format of the game.
 */
static void FMsgU(CCmds* admin, const Text& xml)
{
	admin->Answer(Hk::Message::FMsgU(xml));
}

std::vector<Command> AdminCommands::Messages()
{
	return {
	    AdminCommand(RIGHT_MSG, L"msg", L"<player> <text>", Msg, L"Sends a message to a player."),
	    AdminCommand(RIGHT_MSG, L"msgs", L"<system> <text>", MsgS, L"Sends a message to everyone in a system."),
	    AdminCommand(RIGHT_MSG, L"msgu", L"<text>", MsgU, L"Sends a message to everyone on the server."),
	    AdminCommand(RIGHT_MSG, L"fmsg", L"<player> <xmltext>", FMsg, L"Sends a message in the XML format of the game, for example with colors, to a player."),
	    AdminCommand(RIGHT_MSG, L"fmsgs", L"<system> <xmltext>", FMsgS, L"Sends a message in the XML format of the game to everyone in a system."),
	    AdminCommand(RIGHT_MSG, L"fmsgu", L"<xmltext>", FMsgU, L"Sends a message in the XML format of the game to everyone on the server."),
	};
}
