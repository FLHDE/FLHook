#include "Hooks/Interface.hpp"
#include "Helpers/Helpers.hpp"

namespace Hk::Message
{
	cpp::result<void, Error> Msg(const std::variant<uint, std::wstring>& player, const std::wstring& message)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX)
			return cpp::fail(Error::PlayerNotLoggedIn);

		const CHAT_ID ci = {0};
		const CHAT_ID ciClient = {client};

		const std::wstring wscXML = L"<TRA data=\"0x19BD3A00\" mask=\"-1\"/><TEXT>" + XMLText(message) + L"</TEXT>";
		uint iRet = 0;
		char szBuf[1024];
		if (const auto err = FMsgEncodeXML(wscXML, szBuf, sizeof(szBuf), iRet); err.has_error())
			return cpp::fail(err.error());

		IServerImplHook::SubmitChat(ci, iRet, szBuf, ciClient, -1);
		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> MsgS(const std::variant<std::wstring, uint>& system, const std::wstring& message)
	{
		uint systemId = 0;
		if (!system.index())
		{
			std::wstring systemName = std::get<std::wstring>(system);
			pub::GetSystemID(systemId, wstos(systemName).c_str());
		}
		else
		{
			systemId = std::get<uint>(system);
		}

		// prepare xml
		const std::wstring xml = L"<TRA data=\"0xE6C68400\" mask=\"-1\"/><TEXT>" + XMLText(message) + L"</TEXT>";
		uint ret = 0;
		char buffer[1024];
		if (const auto err = FMsgEncodeXML(xml, buffer, sizeof(buffer), ret); err.has_error())
			return cpp::fail(err.error());

		const CHAT_ID ci = {0};

		// for all players in system...

		CoreGlobals::i()->messageSystem = true;
		for (auto player : Hk::Client::getAllPlayersInSystem(systemId))
		{
			const CHAT_ID ciClient = {player};
			IServerImplHook::SubmitChat(ci, ret, buffer, ciClient, -1);
		}
		CoreGlobals::i()->messageSystem = false;

		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> MsgU(const std::wstring& message)
	{
		const CHAT_ID ci = {0};
		const CHAT_ID ciClient = {0x00010000};

		const std::wstring xml = L"<TRA font=\"1\" color=\"#FFFFFF\"/><TEXT>" + XMLText(message) + L"</TEXT>";
		uint iRet = 0;
		char szBuf[1024];
		if (const auto err = FMsgEncodeXML(xml, szBuf, sizeof(szBuf), iRet); err.has_error())
			return cpp::fail(err.error());

		CoreGlobals::i()->messageUniverse = true;
		IServerImplHook::SubmitChat(ci, iRet, szBuf, ciClient, -1);
		CoreGlobals::i()->messageUniverse = false;
		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> FMsgEncodeXML(const std::wstring& xmlString, char* buffer, uint size, uint& ret)
	{
		XMLReader rdr;
		RenderDisplayList rdl;
		std::wstring wscMsg = L"<?xml version=\"1.0\" encoding=\"UTF-16\"?><RDL><PUSH/>";
		wscMsg += xmlString;
		wscMsg += L"<PARA/><POP/></RDL>\x000A\x000A";
		if (!rdr.read_buffer(rdl, reinterpret_cast<const char*>(wscMsg.c_str()), wscMsg.length() * 2))
			return cpp::fail(Error::WrongXmlSyntax);

		BinaryRDLWriter rdlwrite;
		rdlwrite.write_buffer(rdl, buffer, size, ret);
		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	void FMsgSendChat(ClientId client, const char* buffer, uint size)
	{
		const char* p4 = buffer;
		uint p3 = size;
		uint p2 = 0x00010000;
		uint p1 = client;

		__asm {
        push [p4]
        push [p3]
        push [p2]
        push [p1]
        mov ecx, [HookClient]
        add ecx, 4
        call [RCSendChatMsg]
		}
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> FMsg(ClientId client, const std::wstring& xmlString)
	{
		char szBuf[0xFFFF];
		uint iRet = 0;
		if (const auto err = FMsgEncodeXML(xmlString, szBuf, sizeof(szBuf), iRet); err.has_error())
			return cpp::fail(err.error());

		FMsgSendChat(client, szBuf, iRet);
		return {};
	}

	cpp::result<void, Error> FMsg(const std::variant<uint, std::wstring>& player, const std::wstring& xmlString)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX)
			return cpp::fail(Error::PlayerNotLoggedIn);

		return FMsg(client, xmlString);
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> FMsgS(const std::variant<std::wstring, uint>& system, const std::wstring& xmlString)
	{
		uint systemId = 0;
		if (!system.index())
		{
			std::wstring systemName = std::get<std::wstring>(system);
			pub::GetSystemID(systemId, wstos(systemName).c_str());
		}
		else
		{
			systemId = std::get<uint>(system);
		}
		// encode xml std::string
		char szBuf[0xFFFF];
		uint iRet = 0;
		if (const auto err = FMsgEncodeXML(xmlString, szBuf, sizeof(szBuf), iRet); err.has_error())
			return cpp::fail(err.error());

		// for all players in system...
		for (auto player : Hk::Client::getAllPlayersInSystem(systemId))
		{
			FMsgSendChat(player, szBuf, iRet);
		}

		return {};
	}

	///////////////////////////////////////////////////////////////////////////////////////////////////////////////

	cpp::result<void, Error> FMsgU(const std::wstring& xmlString)
	{
		// encode xml std::string
		char szBuf[0xFFFF];
		uint iRet = 0;
		const auto err = FMsgEncodeXML(xmlString, szBuf, sizeof(szBuf), iRet);
		if (err.has_error())
			return cpp::fail(err.error());

		// for all players
		PlayerData* playerDb = nullptr;
		while ((playerDb = Players.traverse_active(playerDb)))
		{
			ClientId client = playerDb->iOnlineId;
			FMsgSendChat(client, szBuf, iRet);
		}

		return {};
	}

	std::wstring ReadChatText(const void* rdl, uint size)
	{
		BinaryRDLReader reader;
		std::wstring text(size, L'\0');
		uint length = 0;
		reader.extract_text_from_buffer(ToUShort(text.data()), text.size(), length, static_cast<const char*>(rdl), size);
		std::erase(text, L'\0');
		return text;
	}

	// Whether the player ignores the sender with /ignore. Entries with the flag "p" only apply to private messages.
	bool IsIgnored(ClientId client, const std::wstring& sender, bool isPrivate)
	{
		if (!FLHookConfig::c()->userCommands.userCmdIgnore)
			return false;

		const std::wstring name = ToLower(sender);
		return std::ranges::any_of(ClientInfo[client].lstIgnore, [&](const IGNORE_INFO& ignore) {
			if (!isPrivate && ignore.wscFlags.find(L'p') != std::wstring::npos)
				return false;

			const std::wstring ignored = ToLower(ignore.character);
			return ignore.wscFlags.find(L'i') != std::wstring::npos ? name.find(ignored) != std::wstring::npos : name == ignored;
		});
	}

	// The font that the player chose with /set chatfont, for the end of the data in a TRA tag
	std::wstring GetChatFormat(ClientId client)
	{
		uint format = 0;
		if (FLHookConfig::c()->userCommands.userCmdSetChatFont)
		{
			const auto& info = ClientInfo[client];

			if (info.chatSize == CS_SMALL)
				format = 0x90;
			else if (info.chatSize == CS_BIG)
				format = 0x10;

			if (info.chatStyle == CST_BOLD)
				format += 0x01;
			else if (info.chatStyle == CST_ITALIC)
				format += 0x02;
			else if (info.chatStyle == CST_UNDERLINE)
				format += 0x04;
		}
		return std::format(L"{:02X}", format);
	}

	/** Format a chat std::string in accordance with the receiver's preferences and
	send it. Will check that the receiver accepts messages from sender and
	refuses to send if necessary. */
	cpp::result<void, Error> FormatSendChat(uint toClientId, const std::wstring& sender, const std::wstring& text, const std::wstring& textColor)
	{
		if (IsIgnored(toClientId, sender, false))
			return {};

		const std::wstring wscTRADataFormat = GetChatFormat(toClientId);
		const std::wstring wscTRADataSenderColor = L"FFFFFF"; // white

		const std::wstring wscXML = L"<TRA data=\"0x" + wscTRADataSenderColor + wscTRADataFormat + L"\" mask=\"-1\"/><TEXT>" + XMLText(sender) +
		    L": </TEXT>" + L"<TRA data=\"0x" + textColor + wscTRADataFormat + L"\" mask=\"-1\"/><TEXT>" + XMLText(text) + L"</TEXT>";

		if (const auto err = FMsg(toClientId, wscXML); err.has_error())
			return cpp::fail(err.error());

		return {};
	}

	/** Send a player to player message */
	cpp::result<void, Error> SendPrivateChat(uint fromClientId, uint toClientId, const std::wstring& text)
	{
		const auto wscSender = Client::GetCharacterNameByID(fromClientId);
		if (wscSender.has_error())
		{
			Console::ConErr(std::format("Unable to send private chat message from client {}", fromClientId));
			return {};
		}

		if (!IsIgnored(toClientId, wscSender.value(), true))
		{
			if (const auto err = FormatSendChat(toClientId, wscSender.value(), text, L"19BD3A"); err.has_error())
				return cpp::fail(err.error());
		}

		// The sender sees the message even if the receiver ignores it, and doesn't find out about that
		return FormatSendChat(fromClientId, wscSender.value(), text, L"19BD3A");
	}

	/** Send a player to system message */
	void SendSystemChat(uint fromClientId, const std::wstring& text)
	{
		const std::wstring wscSender = ToWChar(Players.GetActiveCharacterName(fromClientId));

		// Get the player's current system.
		uint systemId = 0;
		pub::Player::GetSystem(fromClientId, systemId);

		// For all players in system...
		for (auto player : Hk::Client::getAllPlayersInSystem(systemId))
		{
			// Send the message a player in this system.
			FormatSendChat(player, wscSender, text, L"E6C684");
		}
	}

	/** Send a player to local system message */
	void SendLocalSystemChat(uint fromClientId, const std::wstring& text)
	{
		// Don't even try to send an empty message
		if (text.empty())
		{
			return;
		}

		const auto wscSender = Client::GetCharacterNameByID(fromClientId);
		if (wscSender.has_error())
		{
			Console::ConErr(std::format("Unable to send local system chat message from client {}", fromClientId));
			return;
		}

		// Get the player's current system and location in the system.
		uint systemId = 0;
		pub::Player::GetSystem(fromClientId, systemId);

		uint iFromShip = 0;
		pub::Player::GetShip(fromClientId, iFromShip);

		Vector vFromShipLoc {};
		Matrix mFromShipDir {};
		pub::SpaceObj::GetLocation(iFromShip, vFromShipLoc, mFromShipDir);

		// For all players in system...
		for (auto player : Hk::Client::getAllPlayersInSystem(systemId))
		{
			uint ship = 0;
			pub::Player::GetShip(player, ship);

			Vector vShipLoc {};
			Matrix mShipDir {};
			pub::SpaceObj::GetLocation(ship, vShipLoc, mShipDir);

			// Cheat in the distance calculation. Ignore the y-axis
			// Is player within scanner range (15K) of the sending char.
			if (static_cast<float>(sqrt(pow(vShipLoc.x - vFromShipLoc.x, 2) + pow(vShipLoc.z - vFromShipLoc.z, 2))) > 14999.0f)
				continue;

			// Send the message a player in this system.
			FormatSendChat(player, wscSender.value(), text, L"FF8F40");
		}
	}

	/** Send a player to group message */
	void SendGroupChat(uint fromClientId, const std::wstring& text)
	{
		auto wscSender = ToWChar(Players.GetActiveCharacterName(fromClientId));
		// Format and send the message a player in this group.
		auto lstMembers = Hk::Player::GetGroupMembers(wscSender);
		if (lstMembers.has_error())
		{
			return;
		}

		for (const auto& gm : lstMembers.value())
		{
			FormatSendChat(gm.client, wscSender, text, L"FF7BFF");
		}
	}

	std::wstring FormatMsg(MessageColor color, MessageFormat format, const std::wstring& msg)
	{
		const uint bgrColor = Math::RgbToBgr(static_cast<uint>(color));
		const std::wstring tra = Math::UintToHexString(bgrColor, 6, true) + Math::UintToHexString(static_cast<uint>(format), 2);

		return L"<TRA data=\"" + tra + L"\" mask=\"-1\"/><TEXT>" + XMLText(msg) + L"</TEXT>";
	}
} // namespace Hk::Message

void PrintUserCmdText(ClientId client, const std::wstring& text)
{
	auto newLineChar = text.find(L'\n');
	if (newLineChar == std::wstring::npos)
	{
		std::wstring xml = std::format(L"<TRA data=\"{}\" mask=\"-1\"/><TEXT>{}</TEXT>", FLHookConfig::i()->messages.msgStyle.userCmdStyle, XMLText(text));
		Hk::Message::FMsg(client, xml);
	}
	else
	{
		// Split text into two strings, one from the beginning to the character before newLineChar, and one after newLineChar till the end.
		// It will then recursively call itself for each new line char until the original text is all displayed.
		PrintUserCmdText(client, text.substr(0, newLineChar));
		PrintUserCmdText(client, text.substr(newLineChar + 1, std::wstring::npos));
	}
}

/// Print message to all ships within the specific number of meters of the player.
void PrintLocalUserCmdText(ClientId client, const std::wstring& msg, float distance)
{
	uint ship = 0;
	pub::Player::GetShip(client, ship);

	Vector pos {};
	Matrix rot {};
	pub::SpaceObj::GetLocation(ship, pos, rot);

	uint iSystem = 0;
	pub::Player::GetSystem(client, iSystem);

	// For all players in system...
	PlayerData* playerDb = nullptr;
	while ((playerDb = Players.traverse_active(playerDb)))
	{
		// Get the this player's current system and location in the system.
		ClientId client2 = playerDb->iOnlineId;
		uint iSystem2 = 0;
		pub::Player::GetSystem(client2, iSystem2);
		if (iSystem != iSystem2)
			continue;

		uint ship2 = 0;
		pub::Player::GetShip(client2, ship2);

		Vector pos2 {};
		Matrix rot2 {};
		pub::SpaceObj::GetLocation(ship2, pos2, rot2);

		// Is player within the specified range of the sending char.
		if (Hk::Math::Distance3D(pos, pos2) > distance)
			continue;

		PrintUserCmdText(client2, msg);
	}
}
