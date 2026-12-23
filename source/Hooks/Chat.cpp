#include "Hooks/Interface.hpp"

namespace IServerImplHook
{
	CInGame g_Admin;
	const std::unique_ptr<SubmitData> chatData = std::make_unique<SubmitData>();

	static std::wstring ExtractText(ulong size, void const* rdlReader)
	{
		BinaryRDLReader rdl;
		std::wstring text;
		text.resize(size);
		uint length;
		rdl.extract_text_from_buffer((unsigned short*)text.data(), text.size(), length, (const char*)rdlReader, size);
		std::erase(text, '\0');
		return text;
	}

	// Shows a player the command that they typed
	static void EchoCommand(ClientId client, const std::wstring& text)
	{
		const auto& messages = FLHookConfig::c()->messages;
		if (messages.echoCommands)
			Hk::Message::FMsg(client, L"<TRA data=\"" + messages.msgStyle.msgEchoStyle + L"\" mask=\"-1\"/><TEXT>" + XMLText(text) + L"</TEXT>");
	}

	// The commands of the game that choose who gets the message: /g, /s and /l. Returns false if the text starts with none of them.
	static bool ChooseRecipient(const std::wstring& text, CHAT_ID& cidTo)
	{
		if (text.length() != 2 && !(text.length() > 2 && text[2] == ' '))
			return false;

		switch (text[1])
		{
			case 'g':
				cidTo.iId = SpecialChatIds::GROUP;
				return true;
			case 's':
				cidTo.iId = SpecialChatIds::SYSTEM;
				return true;
			case 'l':
				cidTo.iId = SpecialChatIds::LOCAL;
				return true;
			default:
				return false;
		}
	}

	// Runs an admin command. Returns false if the player is not an admin.
	static bool ProcessAdminCommand(ClientId client, const std::wstring& text)
	{
		const CAccount* acc = Players.FindAccountFromClientID(client);
		const std::string adminFile = CoreGlobals::c()->accPath + wstos(Hk::Client::GetAccountDirName(acc)) + "\\flhookadmin.ini";
		WIN32_FIND_DATA fd;
		HANDLE hFind = FindFirstFile(adminFile.c_str(), &fd);
		if (hFind == INVALID_HANDLE_VALUE)
			return false;
		FindClose(hFind);

		EchoCommand(client, text);
		g_Admin.ReadRights(adminFile);
		g_Admin.client = client;
		g_Admin.wscAdminName = ToWChar(Players.GetActiveCharacterName(client));
		g_Admin.ExecuteCommandString(text.substr(1));
		return true;
	}

	static std::wstring GetNameForEvent(uint chatId)
	{
		if (chatId == SpecialChatIds::CONSOLE)
			return L"console";

		const auto* name = ToWChar(Players.GetActiveCharacterName(chatId));
		return name ? name : L"unknown";
	}

	static void SendChatEvent(CHAT_ID cidFrom, CHAT_ID cidTo, const std::wstring& text)
	{
		std::wstring type;
		switch (cidTo.iId)
		{
			case SpecialChatIds::UNIVERSE:
				type = L"universe";
				break;
			case SpecialChatIds::GROUP:
				type = std::format(L"group grpidto={}", Players.GetGroupID(cidFrom.iId));
				break;
			case SpecialChatIds::SYSTEM:
				type = L"system";
				break;
			case SpecialChatIds::LOCAL:
				type = L"local";
				break;
			default:
				type = std::format(L"player to={} idto={}", GetNameForEvent(cidTo.iId), cidTo.iId);
		}

		ProcessEvent(std::format(L"chat from={} id={} type={} text={}", GetNameForEvent(cidFrom.iId), cidFrom.iId, type, text));
	}

	// Whether the text starts with one of the prefixes in the config that keep a message out of the chat.
	static bool HasSuppressedPrefix(const std::wstring& text)
	{
		const std::wstring lowerText = ToLower(text);
		return std::ranges::any_of(FLHookConfig::c()->general.chatSuppressList, [&](const std::wstring& prefix) { return lowerText.starts_with(prefix); });
	}

	// Returns false if the message must not be sent.
	static bool SubmitChat__Inner(CHAT_ID cidFrom, ulong size, void const* rdlReader, CHAT_ID& cidTo, int)
	{
		TRY_HOOK
		{
			const auto& messages = FLHookConfig::c()->messages;

			// Group join/leave commands are not parsed
			if (cidTo.iId == SpecialChatIds::GROUP_EVENT)
				return true;

			// Anything outside normal bounds is aborted to prevent crashes
			if (cidTo.iId > SpecialChatIds::GROUP_EVENT || cidTo.iId > SpecialChatIds::PLAYER_MAX && cidTo.iId < SpecialChatIds::SPECIAL_BASE)
				return false;

			if (cidFrom.iId == SpecialChatIds::CONSOLE)
				chatData->characterName = L"CONSOLE";
			else if (Hk::Client::IsValidClientID(cidFrom.iId))
				chatData->characterName = Hk::Client::GetCharacterNameByID(cidFrom.iId).value();
			else
				chatData->characterName = L"";

			const std::wstring text = ExtractText(size, rdlReader);

			// if this is a message in system chat then convert it to local unless
			// explicitly overriden by the player using /s.
			if (messages.defaultLocalChat && cidTo.iId == SpecialChatIds::SYSTEM)
				cidTo.iId = SpecialChatIds::LOCAL;

			bool recipientChosen = false;
			if (text[0] == '/')
			{
				if (UserCmd_Process(cidFrom.iId, text))
				{
					EchoCommand(cidFrom.iId, text);
					return false;
				}
				recipientChosen = ChooseRecipient(text, cidTo);
			}
			else if (text[0] == '.' && ProcessAdminCommand(cidFrom.iId, text))
				return false;

			SendChatEvent(cidFrom, cidTo, text);

			// What looks like a command but is none
			if (text[0] == '/' || text[0] == '.')
			{
				EchoCommand(cidFrom.iId, text);
				if (messages.suppressInvalidCommands && !recipientChosen)
					return false;
			}

			if (HasSuppressedPrefix(text))
				return false;
		}
		CATCH_HOOK({})

		return true;
	}

	void __stdcall SubmitChat(CHAT_ID cidFrom, ulong size, void const* rdlReader, CHAT_ID cidTo, int _genArg1)
	{
		LOG_CALL(cidFrom.iId, size, cidTo.iId);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SubmitChat, cidFrom.iId, size, rdlReader, cidTo.iId, _genArg1);
		if (!SubmitChat__Inner(cidFrom, size, rdlReader, cidTo, _genArg1))
			return;
		chatData->inSubmitChat = true;
		if (!skip)
			CALL_SERVER(Server.SubmitChat(cidFrom, size, rdlReader, cidTo, _genArg1));
		chatData->inSubmitChat = false;
		CallPluginsAfter(HookedCall::IServerImpl__SubmitChat, cidFrom.iId, size, rdlReader, cidTo.iId, _genArg1);
	}
} // namespace IServerImplHook
