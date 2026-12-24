#include "Commands/Commands.hpp"

static void Msg(CCmds* admin, const CharacterName& player, const Text& text)
{
	admin->Answer(Hk::Message::Msg(player, text));
}

static void MsgS(CCmds* admin, const Nickname<GameList::Systems>& system, const Text& text)
{
	admin->Answer(Hk::Message::MsgS(system, text));
}

static void MsgU(CCmds* admin, const Text& text)
{
	admin->Answer(Hk::Message::MsgU(text));
}

static void FMsg(CCmds* admin, const CharacterName& player, const Text& xml)
{
	admin->Answer(Hk::Message::FMsg(player, xml));
}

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
