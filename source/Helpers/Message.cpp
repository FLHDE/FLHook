#include "Hooks/Interface.hpp"
#include "Helpers/Helpers.hpp"
#include "Hooks/Engine/Engine.hpp"

namespace Hk::Message
{
	/** @brief Sends a private message from the server to a player. */
	cpp::result<void, Error> Msg(const PlayerRef& player, const std::wstring& message)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX)
			return cpp::fail(Error::PlayerNotLoggedIn);

		const CHAT_ID from = {0};
		const CHAT_ID to = {client};

		const std::wstring xml = L"<TRA data=\"0x19BD3A00\" mask=\"-1\"/><TEXT>" + XMLText(message) + L"</TEXT>";
		uint usedSize = 0;
		char buffer[1024];
		if (const auto err = FMsgEncodeXML(xml, buffer, sizeof(buffer), usedSize); err.has_error())
			return cpp::fail(err.error());

		IServerImplHook::SubmitChat(from, usedSize, buffer, to, -1);
		return {};
	}

	/**
	 * @brief Finds the ID of a system.
	 * @param system The system, as ID or nickname.
	 * @return The ID, or an error if there is no such system.
	 */
	static cpp::result<const uint, Error> GetSystemId(const IdOrName& system)
	{
		if (const auto* id = std::get_if<uint>(&system))
			return *id;

		return Hk::Player::GetSystemByNickname(std::get<std::wstring>(system));
	}

	/** @brief Sends a message from the server to everyone in a system. */
	cpp::result<void, Error> MsgS(const IdOrName& system, const std::wstring& message)
	{
		const auto systemId = GetSystemId(system);
		if (systemId.has_error())
			return cpp::fail(systemId.error());

		const std::wstring xml = L"<TRA data=\"0xE6C68400\" mask=\"-1\"/><TEXT>" + XMLText(message) + L"</TEXT>";
		uint usedSize = 0;
		char buffer[1024];
		if (const auto err = FMsgEncodeXML(xml, buffer, sizeof(buffer), usedSize); err.has_error())
			return cpp::fail(err.error());

		const CHAT_ID from = {0};

		CoreGlobals::Get()->messageSystem = true;
		for (const ClientId player : Hk::Client::GetClientsInSystem(systemId.value()))
		{
			const CHAT_ID to = {player};
			IServerImplHook::SubmitChat(from, usedSize, buffer, to, -1);
		}
		CoreGlobals::Get()->messageSystem = false;

		return {};
	}

	/** @brief Sends a message from the server to everyone. */
	cpp::result<void, Error> MsgU(const std::wstring& message)
	{
		const CHAT_ID from = {0};
		const CHAT_ID to = {0x00010000};

		const std::wstring xml = L"<TRA font=\"1\" color=\"#FFFFFF\"/><TEXT>" + XMLText(message) + L"</TEXT>";
		uint usedSize = 0;
		char buffer[1024];
		if (const auto err = FMsgEncodeXML(xml, buffer, sizeof(buffer), usedSize); err.has_error())
			return cpp::fail(err.error());

		CoreGlobals::Get()->messageUniverse = true;
		IServerImplHook::SubmitChat(from, usedSize, buffer, to, -1);
		CoreGlobals::Get()->messageUniverse = false;
		return {};
	}

	/** @brief Turns a message with its format into what the game sends. */
	cpp::result<void, Error> FMsgEncodeXML(const std::wstring& xmlString, char* buffer, uint size, uint& usedSize)
	{
		XMLReader reader;
		RenderDisplayList rdl;
		std::wstring message = L"<?xml version=\"1.0\" encoding=\"UTF-16\"?><RDL><PUSH/>";
		message += xmlString;
		message += L"<PARA/><POP/></RDL>\x000A\x000A";
		if (!reader.read_buffer(rdl, reinterpret_cast<const char*>(message.c_str()), message.length() * 2))
			return cpp::fail(Error::WrongXmlSyntax);

		BinaryRDLWriter writer;
		writer.write_buffer(rdl, buffer, size, usedSize);
		return {};
	}

	/** @brief Sends a message that FMsgEncodeXML has made. */
	void FMsgSendChat(ClientId client, const char* buffer, uint size)
	{
		IEngineHook::SendChatPacket(client, 0x10000, size, buffer);
	}

	/** @brief Sends a message with a format to a player. */
	cpp::result<void, Error> FMsg(ClientId client, const std::wstring& xmlString)
	{
		char buffer[0xFFFF];
		uint usedSize = 0;
		if (const auto err = FMsgEncodeXML(xmlString, buffer, sizeof(buffer), usedSize); err.has_error())
			return cpp::fail(err.error());

		FMsgSendChat(client, buffer, usedSize);
		return {};
	}

	/** @brief Sends a message with a format to a player. */
	cpp::result<void, Error> FMsg(const PlayerRef& player, const std::wstring& xmlString)
	{
		ClientId client = Hk::Client::ExtractClientID(player);

		if (client == UINT_MAX)
			return cpp::fail(Error::PlayerNotLoggedIn);

		return FMsg(client, xmlString);
	}

	/** @brief Sends a message with a format to everyone in a system. */
	cpp::result<void, Error> FMsgS(const IdOrName& system, const std::wstring& xmlString)
	{
		const auto systemId = GetSystemId(system);
		if (systemId.has_error())
			return cpp::fail(systemId.error());

		char buffer[0xFFFF];
		uint usedSize = 0;
		if (const auto err = FMsgEncodeXML(xmlString, buffer, sizeof(buffer), usedSize); err.has_error())
			return cpp::fail(err.error());

		for (const ClientId player : Hk::Client::GetClientsInSystem(systemId.value()))
		{
			FMsgSendChat(player, buffer, usedSize);
		}

		return {};
	}

	/** @brief Sends a message with a format to everyone. */
	cpp::result<void, Error> FMsgU(const std::wstring& xmlString)
	{
		char buffer[0xFFFF];
		uint usedSize = 0;
		if (const auto err = FMsgEncodeXML(xmlString, buffer, sizeof(buffer), usedSize); err.has_error())
			return cpp::fail(err.error());

		for (const ClientId client : Hk::Client::GetClients())
			FMsgSendChat(client, buffer, usedSize);

		return {};
	}

	/** @brief Reads the text of a chat packet, as the hooks SubmitChat and SendChat get it. */
	std::wstring ReadChatText(const void* rdl, uint size)
	{
		BinaryRDLReader reader;
		std::wstring text(size, L'\0');
		uint length = 0;
		reader.extract_text_from_buffer(ToUShort(text.data()), text.size(), length, static_cast<const char*>(rdl), size);
		std::erase(text, L'\0');
		return text;
	}

	/** @brief Checks whether a player ignores somebody with /ignore. */
	bool IsIgnored(ClientId client, const std::wstring& sender, bool isPrivate)
	{
		const std::wstring name = ToLower(sender);
		return std::ranges::any_of(ClientInfo[client].ignoreList, [&](const IgnoreInfo& ignore) {
			if (!isPrivate && ignore.flags.find(L'p') != std::wstring::npos)
				return false;

			const std::wstring ignored = ToLower(ignore.character);
			return ignore.flags.find(L'i') != std::wstring::npos ? name.find(ignored) != std::wstring::npos : name == ignored;
		});
	}

	/** @brief Finds the font that a player has chosen with /set chatfont. */
	std::wstring GetChatFormat(ClientId client)
	{
		uint format = 0;
		const auto& info = ClientInfo[client];
		if (info.chatSize == ChatSize::Small)
			format = 0x90;
		else if (info.chatSize == ChatSize::Big)
			format = 0x10;

		if (info.chatStyle == ChatStyle::Bold)
			format += 0x01;
		else if (info.chatStyle == ChatStyle::Italic)
			format += 0x02;
		else if (info.chatStyle == ChatStyle::Underline)
			format += 0x04;
		return std::format(L"{:02X}", format);
	}

	/** @brief Sends a chat message in the font that the receiver has chosen. */
	cpp::result<void, Error> FormatSendChat(uint toClientId, const std::wstring& sender, const std::wstring& text, const std::wstring& textColor)
	{
		if (IsIgnored(toClientId, sender, false))
			return {};

		const std::wstring traDataFormat = GetChatFormat(toClientId);
		const std::wstring traDataSenderColor = L"FFFFFF"; // white

		const std::wstring xml = L"<TRA data=\"0x" + traDataSenderColor + traDataFormat + L"\" mask=\"-1\"/><TEXT>" + XMLText(sender) + L": </TEXT>" +
		    L"<TRA data=\"0x" + textColor + traDataFormat + L"\" mask=\"-1\"/><TEXT>" + XMLText(text) + L"</TEXT>";

		if (const auto err = FMsg(toClientId, xml); err.has_error())
			return cpp::fail(err.error());

		return {};
	}

	/** @brief Sends a private chat message, which the sender sees too. */
	cpp::result<void, Error> SendPrivateChat(uint fromClientId, uint toClientId, const std::wstring& text)
	{
		const auto sender = Client::GetCharacterNameByID(fromClientId);
		if (sender.has_error())
		{
			Console::ConErr(std::format("Unable to send private chat message from client {}", fromClientId));
			return {};
		}

		if (!IsIgnored(toClientId, sender.value(), true))
		{
			if (const auto err = FormatSendChat(toClientId, sender.value(), text, L"19BD3A"); err.has_error())
				return cpp::fail(err.error());
		}

		// The sender sees the message even if the receiver ignores it, and doesn't find out about that
		const auto sent = FormatSendChat(fromClientId, sender.value(), text, L"19BD3A");
		CallPluginsAfter(HookedCall::FLHook__SendPrivateChat, fromClientId, toClientId, text);
		return sent;
	}

	/** @brief Sends a chat message to the system of a player. */
	void SendSystemChat(uint fromClientId, const std::wstring& text)
	{
		const std::wstring sender = ToWChar(Players.GetActiveCharacterName(fromClientId));

		uint systemId = 0;
		pub::Player::GetSystem(fromClientId, systemId);

		for (const ClientId player : Hk::Client::GetClientsInSystem(systemId))
		{
			FormatSendChat(player, sender, text, L"E6C684");
		}
	}

	/** @brief Sends a chat message to everyone on the server. */
	void SendUniverseChat(uint fromClientId, const std::wstring& text)
	{
		char buffer[0x1000];
		uint usedSize = 0;
		if (FMsgEncodeXML(L"<TEXT>" + XMLText(text) + L"</TEXT>", buffer, sizeof(buffer), usedSize).has_value())
			IServerImplHook::SubmitChat({fromClientId}, usedSize, buffer, {SpecialChatIds::UNIVERSE}, -1);
	}

	/** @brief Finds out who reads what a player writes if they don't choose somebody. */
	uint GetNormalRecipient(ClientId client)
	{
		switch (FLHookConfig::GetConst()->messages.defaultChat)
		{
			case FLHookConfig::ChatRange::Local:
				return SpecialChatIds::LOCAL;
			case FLHookConfig::ChatRange::Universe:
				// Who doesn't read the other systems would not get their answers either
				return ClientInfo[client].readsUniverseChat ? SpecialChatIds::UNIVERSE : SpecialChatIds::SYSTEM;
			default:
				return SpecialChatIds::SYSTEM;
		}
	}

	/** @brief Sends a chat message to everyone who is near a player. */
	void SendLocalSystemChat(uint fromClientId, const std::wstring& text)
	{
		if (text.empty())
		{
			return;
		}

		const auto sender = Client::GetCharacterNameByID(fromClientId);
		if (sender.has_error())
		{
			Console::ConErr(std::format("Unable to send local system chat message from client {}", fromClientId));
			return;
		}

		uint systemId = 0;
		pub::Player::GetSystem(fromClientId, systemId);

		uint fromShip = 0;
		pub::Player::GetShip(fromClientId, fromShip);

		Vector fromPosition {};
		Matrix fromOrientation {};
		pub::SpaceObj::GetLocation(fromShip, fromPosition, fromOrientation);

		for (const ClientId player : Hk::Client::GetClientsInSystem(systemId))
		{
			uint ship = 0;
			pub::Player::GetShip(player, ship);

			Vector position {};
			Matrix orientation {};
			pub::SpaceObj::GetLocation(ship, position, orientation);

			// Only players in the range of the scanner. The height is ignored.
			if (static_cast<float>(sqrt(pow(position.x - fromPosition.x, 2) + pow(position.z - fromPosition.z, 2))) > 14999.0f)
				continue;

			FormatSendChat(player, sender.value(), text, L"FF8F40");
		}
	}

	/** @brief Sends a chat message to the group of a player. */
	void SendGroupChat(uint fromClientId, const std::wstring& text)
	{
		auto sender = ToWChar(Players.GetActiveCharacterName(fromClientId));
		auto members = Hk::Player::GetGroupMembers(sender);
		if (members.has_error())
		{
			return;
		}

		for (const auto& member : members.value())
		{
			FormatSendChat(member.client, sender, text, L"FF7BFF");
		}
	}

	/** @brief Gives a message a format. */
	std::wstring FormatMsg(MessageColor color, MessageFormat format, const std::wstring& message)
	{
		const uint bgrColor = Math::RgbToBgr(static_cast<uint>(color));
		const std::wstring traData = Math::UintToHexString(bgrColor, 6, true) + Math::UintToHexString(static_cast<uint>(format), 2);

		return L"<TRA data=\"" + traData + L"\" mask=\"-1\"/><TEXT>" + XMLText(message) + L"</TEXT>";
	}

	/** @brief Prepares a text of the game for those functions of the game that show one, for example pub::Player::DisplayMissionMessage. */
	FmtStr CreateText(uint text)
	{
		return JoinTexts(text, {});
	}

	/** @brief Puts texts of the game together. */
	FmtStr JoinTexts(uint format, const std::vector<uint>& texts)
	{
		FmtStr result(format, nullptr);
		result.begin_mad_lib(format);
		for (const uint text : texts)
			result.append_string(text);
		result.end_mad_lib();
		return result;
	}
} // namespace Hk::Message

/** @brief Sends a player the answer to a command. */
void PrintUserCmdText(ClientId client, const std::wstring& text)
{
	auto lineEnd = text.find(L'\n');
	if (lineEnd == std::wstring::npos)
	{
		Hk::Message::FMsg(client, FLHookConfig::Get()->messages.styles.userCommands.Apply(text));
	}
	else
	{
		// The first line, and then the others in the same way
		PrintUserCmdText(client, text.substr(0, lineEnd));
		PrintUserCmdText(client, text.substr(lineEnd + 1, std::wstring::npos));
	}
}

/** @brief Sends a message to everyone near a player, and to the player as well. */
void PrintLocalUserCmdText(ClientId client, const std::wstring& message, float distance)
{
	uint ship = 0;
	pub::Player::GetShip(client, ship);

	Vector position {};
	Matrix orientation {};
	pub::SpaceObj::GetLocation(ship, position, orientation);

	uint systemId = 0;
	pub::Player::GetSystem(client, systemId);

	for (const ClientId client2 : Hk::Client::GetClientsInSystem(systemId))
	{
		uint ship2 = 0;
		pub::Player::GetShip(client2, ship2);

		Vector position2 {};
		Matrix orientation2 {};
		pub::SpaceObj::GetLocation(ship2, position2, orientation2);

		if (Hk::Math::Distance3D(position, position2) > distance)
			continue;

		PrintUserCmdText(client2, message);
	}
}
