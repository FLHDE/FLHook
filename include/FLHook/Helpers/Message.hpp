#pragma once

#include <FLHook/FLCore.hpp>
#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Helpers/MessageStyle.hpp>
#include <FLHook/Types.hpp>

#include <string>
#include <variant>
#include <vector>

/** @brief Who a message is for, if it is not a single player. */
struct SpecialChatIds
{
	enum : uint
	{
		CONSOLE = 0,

		PLAYER_MIN = 1,
		PLAYER_MAX = 249,

		SPECIAL_BASE = 0x10000,
		UNIVERSE = SPECIAL_BASE | 0,
		SYSTEM = SPECIAL_BASE | 1,
		LOCAL = SPECIAL_BASE | 2,
		GROUP = SPECIAL_BASE | 3,
		GROUP_EVENT = SPECIAL_BASE | 4
	};
};

/**
 * @brief Sends a player the answer to a command. Each line is a message of its own.
 * @param client The player.
 * @param text The text.
 */
DLL void PrintUserCmdText(ClientId client, const std::wstring& text);

/**
 * @brief Tells a player the reason if something did not work, so that a command can stop: if (HasFailed(client, cash)) return;
 * @param client The player.
 * @param result What a function has returned.
 * @return True if it did not work.
 */
template<typename T>
bool HasFailed(ClientId client, const cpp::result<T, Error>& result)
{
	if (result.has_error())
		PrintUserCmdText(client, Hk::Err::ErrGetText(result.error()));
	return result.has_error();
}

/**
 * @brief Sends a message to everyone near a player, and to the player as well.
 * @param client The player.
 * @param text The text.
 * @param distance How near, in meters.
 */
DLL void PrintLocalUserCmdText(ClientId client, const std::wstring& text, float distance);

namespace Hk::Message
{
	/**
	 * @brief Reads the text of a chat packet, as the hooks SubmitChat and SendChat get it.
	 * @param rdl The packet.
	 * @param size The number of bytes.
	 * @return The text.
	 */
	DLL std::wstring ReadChatText(const void* rdl, uint size);

	/**
	 * @brief Sends a private message from the server to a player.
	 * @param player The player, as client ID or name of the character.
	 * @param message The message.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Msg(const PlayerRef& player, const std::wstring& message);

	/**
	 * @brief Sends a message from the server to everyone in a system.
	 * @param system The system, as nickname or ID.
	 * @param message The message.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MsgS(const IdOrName& system, const std::wstring& message);

	/**
	 * @brief Sends a message from the server to everyone.
	 * @param message The message.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MsgU(const std::wstring& message);

	/**
	 * @brief Turns a message with its format into what the game sends.
	 * @param xmlString The message, e.g. from FormatMsg.
	 * @param buffer Receives the result.
	 * @param size The number of bytes that fit in there.
	 * @param usedSize Receives the number of bytes that were used.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsgEncodeXML(const std::wstring& xmlString, char* buffer, uint size, uint& usedSize);

	/**
	 * @brief Sends a message that FMsgEncodeXML has made.
	 * @param client The player.
	 * @param buffer The message.
	 * @param size The number of bytes.
	 */
	DLL void FMsgSendChat(ClientId client, const char* buffer, uint size);

	/**
	 * @brief Sends a message with a format to a player.
	 * @param client The player.
	 * @param xmlString The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsg(ClientId client, const std::wstring& xmlString);

	/**
	 * @brief Sends a message with a format to a player.
	 * @param player The player, as client ID or name of the character.
	 * @param xmlString The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsg(const PlayerRef& player, const std::wstring& xmlString);

	/**
	 * @brief Sends a message with a format to everyone in a system.
	 * @param system The system, as nickname or ID.
	 * @param xmlString The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsgS(const IdOrName& system, const std::wstring& xmlString);

	/**
	 * @brief Sends a message with a format to everyone.
	 * @param xmlString The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsgU(const std::wstring& xmlString);

	/**
	 * @brief Gives a message a format.
	 * @param color The color.
	 * @param format The style and size of the font.
	 * @param message The message.
	 * @return The message for the functions whose names start with FMsg.
	 */
	DLL std::wstring FormatMsg(MessageColor color, MessageFormat format, const std::wstring& message);

	/**
	 * @brief Sends a chat message in the font that the receiver has chosen. Nothing is sent if they ignore the sender.
	 * @param toClientId The player who receives it.
	 * @param sender The name of the sender.
	 * @param text The text.
	 * @param textColor The color as six hexadecimal digits, blue first.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FormatSendChat(uint toClientId, const std::wstring& sender, const std::wstring& text, const std::wstring& textColor);

	/**
	 * @brief Sends a chat message to the group of a player.
	 * @param fromClientId The player who sends it.
	 * @param text The text.
	 */
	DLL void SendGroupChat(uint fromClientId, const std::wstring& text);

	/**
	 * @brief Sends a chat message to everyone who is near a player.
	 * @param fromClientId The player who sends it.
	 * @param text The text.
	 */
	DLL void SendLocalSystemChat(uint fromClientId, const std::wstring& text);

	/**
	 * @brief Sends a private chat message, which the sender sees too.
	 * @param fromClientId The player who sends it.
	 * @param toClientId The player who receives it.
	 * @param text The text.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SendPrivateChat(uint fromClientId, uint toClientId, const std::wstring& text);

	/**
	 * @brief Sends a chat message to the system of a player.
	 * @param fromClientId The player who sends it.
	 * @param text The text.
	 */
	DLL void SendSystemChat(uint fromClientId, const std::wstring& text);

	/**
	 * @brief Sends a chat message to everyone on the server. If an admin has switched off /universe, only the player is told about it.
	 * @param fromClientId The player who sends it.
	 * @param text The text.
	 */
	DLL void SendUniverseChat(uint fromClientId, const std::wstring& text);

	/**
	 * @brief Finds out who reads what a player writes if they don't choose somebody. That depends on the settings of the server and on /set universechat.
	 * @param client The player.
	 * @return SpecialChatIds::SYSTEM, LOCAL or UNIVERSE.
	 */
	DLL uint GetNormalRecipient(ClientId client);

	/**
	 * @brief Prepares a text of the game for those functions of the game that show one, for example pub::Player::DisplayMissionMessage.
	 * @param text The number of the text. 0 is an empty text.
	 * @return The text.
	 */
	DLL FmtStr CreateText(uint text);

	/**
	 * @brief Puts texts of the game together.
	 * @param format The number of the text with the places for the others, for example 16163, which is "%s0 %s1".
	 * @param texts The numbers of the others.
	 * @return The text.
	 */
	DLL FmtStr JoinTexts(uint format, const std::vector<uint>& texts);
} // namespace Hk::Message
