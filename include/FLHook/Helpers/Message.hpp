#pragma once

#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Helpers/MessageStyle.hpp>
#include <FLHook/Types.hpp>

#include <string>
#include <variant>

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
	 * @param wscMessage The message.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> Msg(const std::variant<uint, std::wstring>& player, const std::wstring& wscMessage);

	/**
	 * @brief Sends a message from the server to everyone in a system.
	 * @param system The system, as nickname or ID.
	 * @param wscMessage The message.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MsgS(const std::variant<std::wstring, uint>& system, const std::wstring& wscMessage);

	/**
	 * @brief Sends a message from the server to everyone.
	 * @param wscMessage The message.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> MsgU(const std::wstring& wscMessage);

	/**
	 * @brief Turns a message with its format into what the game sends.
	 * @param wscXml The message, e.g. from FormatMsg.
	 * @param szBuf Receives the result.
	 * @param iSize The number of bytes that fit in there.
	 * @param iRet Receives the number of bytes that were used.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsgEncodeXML(const std::wstring& wscXml, char* szBuf, uint iSize, uint& iRet);

	/**
	 * @brief Sends a message that FMsgEncodeXML has made.
	 * @param client The player.
	 * @param szBuf The message.
	 * @param iSize The number of bytes.
	 */
	DLL void FMsgSendChat(ClientId client, const char* szBuf, uint iSize);

	/**
	 * @brief Sends a message with a format to a player.
	 * @param client The player.
	 * @param wscXML The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsg(ClientId client, const std::wstring& wscXML);

	/**
	 * @brief Sends a message with a format to a player.
	 * @param player The player, as client ID or name of the character.
	 * @param wscXML The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsg(const std::variant<uint, std::wstring>& player, const std::wstring& wscXML);

	/**
	 * @brief Sends a message with a format to everyone in a system.
	 * @param system The system, as nickname or ID.
	 * @param wscXML The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsgS(const std::variant<std::wstring, uint>& system, const std::wstring& wscXML);

	/**
	 * @brief Sends a message with a format to everyone.
	 * @param wscXML The message, e.g. from FormatMsg.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FMsgU(const std::wstring& wscXML);

	/**
	 * @brief Gives a message a format.
	 * @param color The color.
	 * @param format The style and size of the font.
	 * @param msg The message.
	 * @return The message for the functions whose names start with FMsg.
	 */
	DLL std::wstring FormatMsg(MessageColor color, MessageFormat format, const std::wstring& msg);

	/**
	 * @brief Sends a chat message in the font that the receiver has chosen. Nothing is sent if they ignore the sender.
	 * @param iToClientId The player who receives it.
	 * @param wscSender The name of the sender.
	 * @param text The text.
	 * @param textColor The color as six hexadecimal digits, blue first.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> FormatSendChat(uint iToClientId, const std::wstring& wscSender, const std::wstring& text, const std::wstring& textColor);

	/**
	 * @brief Sends a chat message to the group of a player.
	 * @param iFromClientId The player who sends it.
	 * @param text The text.
	 */
	DLL void SendGroupChat(uint iFromClientId, const std::wstring& text);

	/**
	 * @brief Sends a chat message to everyone who is near a player.
	 * @param iFromClientId The player who sends it.
	 * @param text The text.
	 */
	DLL void SendLocalSystemChat(uint iFromClientId, const std::wstring& text);

	/**
	 * @brief Sends a private chat message, which the sender sees too.
	 * @param iFromClientId The player who sends it.
	 * @param iToClientId The player who receives it.
	 * @param text The text.
	 * @return An error if it did not work.
	 */
	DLL cpp::result<void, Error> SendPrivateChat(uint iFromClientId, uint iToClientId, const std::wstring& text);

	/**
	 * @brief Sends a chat message to the system of a player.
	 * @param iFromClientId The player who sends it.
	 * @param text The text.
	 */
	DLL void SendSystemChat(uint iFromClientId, const std::wstring& text);
} // namespace Hk::Message
