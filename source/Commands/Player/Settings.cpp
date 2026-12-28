#include "Commands/Commands.hpp"

/** @brief What a player can type after /set diemsg. */
enum class DeathMessages
{
	All = DIEMSG_ALL,
	System = DIEMSG_SYSTEM,
	Self = DIEMSG_SELF,
	None = DIEMSG_NONE,
};

/**
 * @brief The command /set diemsg: sets whose death messages a player sees.
 * @param client The player.
 * @param shown Whose messages.
 */
static void UserCmd_SetDieMsg(ClientId client, DeathMessages shown)
{
	if (!FLHookConfig::i()->messages.dieMsg)
	{
		PrintUserCmdText(client, L"This server shows no messages about deaths.");
		return;
	}

	const auto deathMessages = static_cast<DIEMSGTYPE>(shown);

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniWrite(settingsFile, "settings", "DieMsg", std::to_string(deathMessages));

	ClientInfo[client].deathMessages = deathMessages;

	PrintUserCmdText(client, L"Saved.");
}

/** @brief What a player can type after /set diemsgsize. */
enum class DeathMessageSize
{
	Small = CS_SMALL,
	Default = CS_DEFAULT,
};

/**
 * @brief The command /set diemsgsize: sets the text size of death messages.
 * @param client The player.
 * @param size The size.
 */
static void UserCmd_SetDieMsgSize(ClientId client, DeathMessageSize size)
{
	const auto deathMessageSize = static_cast<CHATSIZE>(size);

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniWrite(settingsFile, "Settings", "DieMsgSize", std::to_string(deathMessageSize));

	ClientInfo[client].deathMessageSize = deathMessageSize;

	PrintUserCmdText(client, L"Saved.");
}

/** @brief What a player can type after /set chatfont. */
enum class FontSize
{
	Small = CS_SMALL,
	Default = CS_DEFAULT,
	Big = CS_BIG,
};

/** @brief What a player can type after the size. */
enum class FontStyle
{
	Default = CST_DEFAULT,
	Bold = CST_BOLD,
	Italic = CST_ITALIC,
	Underline = CST_UNDERLINE,
};

/**
 * @brief The command /set chatfont: sets the font of chat.
 * @param client The player.
 * @param size The size.
 * @param style The style.
 */
static void UserCmd_SetChatFont(ClientId client, FontSize size, FontStyle style)
{
	const auto chatSize = static_cast<CHATSIZE>(size);
	const auto chatStyle = static_cast<CHATSTYLE>(style);

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));
	IniWrite(settingsFile, "settings", "ChatSize", std::to_string(chatSize));
	IniWrite(settingsFile, "settings", "ChatStyle", std::to_string(chatStyle));

	ClientInfo[client].chatSize = chatSize;
	ClientInfo[client].chatStyle = chatStyle;

	PrintUserCmdText(client, L"Saved.");
}

std::vector<Command> PlayerCommands::Settings()
{
	return {
	    PlayerCommand(L"/set diemsg", L"<all/system/self/none>", UserCmd_SetDieMsg, L"Sets whose death messages you see."),
	    PlayerCommand(L"/set diemsgsize", L"<small/default>", UserCmd_SetDieMsgSize, L"Sets the text size of death messages."),
	    PlayerCommand(L"/set chatfont", L"<small/default/big> <default/bold/italic/underline>", UserCmd_SetChatFont, L"Sets the font of chat."),
	};
}
