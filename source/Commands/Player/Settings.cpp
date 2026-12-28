#include "Commands/Commands.hpp"

/**
 * @brief The command /set diemsg: sets whose death messages a player sees.
 * @param client The player.
 * @param shown Whose messages.
 */
static void UserCmdSetDieMsg(ClientId client, ShownDeathMessages shown)
{
	if (!FLHookConfig::Get()->messages.dieMsg)
	{
		PrintUserCmdText(client, L"This server shows no messages about deaths.");
		return;
	}

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniWrite(settingsFile, "settings", "DieMsg", std::to_string(static_cast<int>(shown)));

	ClientInfo[client].deathMessages = shown;

	PrintUserCmdText(client, L"Saved.");
}

/** @brief What a player can type after /set diemsgsize. */
enum class DeathMessageSize
{
	Small = static_cast<int>(ChatSize::Small),
	Default = static_cast<int>(ChatSize::Default),
};

/**
 * @brief The command /set diemsgsize: sets the text size of death messages.
 * @param client The player.
 * @param size The size.
 */
static void UserCmdSetDieMsgSize(ClientId client, DeathMessageSize size)
{
	const auto deathMessageSize = static_cast<ChatSize>(size);

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniWrite(settingsFile, "Settings", "DieMsgSize", std::to_string(static_cast<int>(deathMessageSize)));

	ClientInfo[client].deathMessageSize = deathMessageSize;

	PrintUserCmdText(client, L"Saved.");
}

/**
 * @brief The command /set chatfont: sets the font of chat.
 * @param client The player.
 * @param size The size.
 * @param style The style.
 */
static void UserCmdSetChatFont(ClientId client, ChatSize size, ChatStyle style)
{
	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniWrite(settingsFile, "settings", "ChatSize", std::to_string(static_cast<int>(size)));
	IniWrite(settingsFile, "settings", "ChatStyle", std::to_string(static_cast<int>(style)));

	ClientInfo[client].chatSize = size;
	ClientInfo[client].chatStyle = style;

	PrintUserCmdText(client, L"Saved.");
}

/**
 * @brief The command /set universechat: decides whether a player reads what others write to everyone. They always read those in their own system, because the
 * normal chat can go to everyone too.
 * @param client The player.
 * @param isShown Whether they want to read it.
 */
static void UserCmdSetUniverseChat(ClientId client, bool isShown)
{
	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniWrite(settingsFile, "settings", "UniverseChat", isShown ? "1" : "0");

	ClientInfo[client].readsUniverseChat = isShown;

	PrintUserCmdText(client, isShown ? L"You read messages from the whole universe now." : L"You only read messages from your own system now.");
}

/** @brief The commands for the settings of a player. */
std::vector<Command> PlayerCommands::Settings()
{
	return {
	    PlayerCommand(L"/set diemsg", L"<all/system/self/none>", UserCmdSetDieMsg, L"Sets whose death messages you see."),
	    PlayerCommand(L"/set diemsgsize", L"<small/default>", UserCmdSetDieMsgSize, L"Sets the text size of death messages."),
	    PlayerCommand(L"/set chatfont", L"<small/default/big> <default/bold/italic/underline>", UserCmdSetChatFont, L"Sets the font of chat."),
	    PlayerCommand(L"/set universechat", L"<on/off>", UserCmdSetUniverseChat, L"Decides whether you read what players in other systems write to everyone."),
	};
}
