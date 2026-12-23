#pragma once

#include <FLHook/Helpers/Error.hpp>
#include <FLHook/Helpers/MessageStyle.hpp>
#include <FLHook/Types.hpp>

#include <string>
#include <variant>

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

DLL void PrintUserCmdText(ClientId client, const std::wstring& text);
DLL void PrintLocalUserCmdText(ClientId client, const std::wstring& text, float distance);

namespace Hk::Message
{
	//! The text of a chat packet, as the hooks SubmitChat and SendChat get it
	DLL std::wstring ReadChatText(const void* rdl, uint size);
	DLL cpp::result<void, Error> Msg(const std::variant<uint, std::wstring>& player, const std::wstring& wscMessage);
	DLL cpp::result<void, Error> MsgS(const std::variant<std::wstring, uint>& system, const std::wstring& wscMessage);
	DLL cpp::result<void, Error> MsgU(const std::wstring& wscMessage);
	DLL cpp::result<void, Error> FMsgEncodeXML(const std::wstring& wscXml, char* szBuf, uint iSize, uint& iRet);
	DLL void FMsgSendChat(ClientId client, const char* szBuf, uint iSize);
	DLL cpp::result<void, Error> FMsg(ClientId client, const std::wstring& wscXML);
	DLL cpp::result<void, Error> FMsg(const std::variant<uint, std::wstring>& player, const std::wstring& wscXML);
	DLL cpp::result<void, Error> FMsgS(const std::variant<std::wstring, uint>& system, const std::wstring& wscXML);
	DLL cpp::result<void, Error> FMsgU(const std::wstring& wscXML);
	DLL std::wstring FormatMsg(MessageColor color, MessageFormat format, const std::wstring& msg);
	DLL cpp::result<void, Error> FormatSendChat(uint iToClientId, const std::wstring& wscSender, const std::wstring& text, const std::wstring& textColor);
	DLL void SendGroupChat(uint iFromClientId, const std::wstring& text);
	DLL void SendLocalSystemChat(uint iFromClientId, const std::wstring& text);
	DLL cpp::result<void, Error> SendPrivateChat(uint iFromClientId, uint iToClientId, const std::wstring& text);
	DLL void SendSystemChat(uint iFromClientId, const std::wstring& text);
} // namespace Hk::Message
