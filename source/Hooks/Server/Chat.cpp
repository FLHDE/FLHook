#include "Hooks/Interface.hpp"
#include "Commands/Commands.hpp"
#include "Window/Window.hpp"

namespace IServerImplHook
{
	CInGame inGameAdmin;
	const std::unique_ptr<SubmitData> chatData = std::make_unique<SubmitData>();

	/**
	 * @brief Shows a player the command that they typed.
	 * @param client The player.
	 * @param text The command.
	 */
	static void EchoCommand(ClientId client, const std::wstring& text)
	{
		const auto& messages = FLHookConfig::GetConst()->messages;
		if (messages.echoCommands)
			Hk::Message::FMsg(client, messages.styles.echo.Apply(text));
	}

	/**
	 * @brief Reads the commands of the game that choose who gets a message, for example /g or /group.
	 * @param text The message.
	 * @param to Receives who gets it.
	 * @return False if the text starts with none of them.
	 */
	static bool ChooseRecipient(const std::wstring& text, CHAT_ID& to)
	{
		static const std::map<std::wstring, uint> recipients = {
		    {L"/g", SpecialChatIds::GROUP},
		    {L"/group", SpecialChatIds::GROUP},
		    {L"/s", SpecialChatIds::SYSTEM},
		    {L"/system", SpecialChatIds::SYSTEM},
		    {L"/l", SpecialChatIds::LOCAL},
		    {L"/local", SpecialChatIds::LOCAL},
		};
		const auto recipient = recipients.find(text.substr(0, text.find(L' ')));
		if (recipient == recipients.end())
			return false;

		to.iId = recipient->second;
		return true;
	}

	/**
	 * @brief Checks whether a player may write to everyone. The game has the same commands as FLHook, but the settings can switch them off.
	 * @param text The message.
	 * @param to Who gets it.
	 * @return False if it is a message to everyone, and those are switched off.
	 */
	static bool IsUniverseAllowed(const std::wstring& text, CHAT_ID to)
	{
		const auto command = ToLower(text.substr(0, text.find(L' ')));
		const bool isToUniverse = to.iId == SpecialChatIds::UNIVERSE || command == L"/u" || command == L"/universe";
		return !isToUniverse || FindCommand(GetPlayerCommands(), L"/universe").command;
	}

	/**
	 * @brief Checks whether a message can be an admin command, and not only text like "...".
	 * @param text The message.
	 * @return True if that is the case.
	 */
	static bool IsAdminCommand(const std::wstring& text)
	{
		return text.size() > 1 && text[0] == '.' && iswalpha(text[1]);
	}

	/**
	 * @brief Runs an admin command.
	 * @param client The player.
	 * @param text The command.
	 * @return False if the player is not an admin.
	 */
	static bool ProcessAdminCommand(ClientId client, const std::wstring& text)
	{
		const CAccount* account = Players.FindAccountFromClientID(client);
		const std::string adminFile = Hk::Client::GetAccountFolder(account) + "flhookadmin.ini";
		WIN32_FIND_DATA findData;
		HANDLE search = FindFirstFile(adminFile.c_str(), &findData);
		if (search == INVALID_HANDLE_VALUE)
			return false;
		FindClose(search);

		EchoCommand(client, text);
		inGameAdmin.ReadRights(adminFile);
		inGameAdmin.client = client;
		inGameAdmin.adminName = ToWChar(Players.GetActiveCharacterName(client));
		inGameAdmin.ExecuteCommandString(text.substr(1));
		return true;
	}

	/**
	 * @brief Finds the name of a player for an event.
	 * @param chatId The client ID, or the ID of the console.
	 * @return The name.
	 */
	static std::wstring GetNameForEvent(uint chatId)
	{
		if (chatId == SpecialChatIds::CONSOLE)
			return L"console";

		const auto* name = ToWChar(Players.GetActiveCharacterName(chatId));
		return name ? name : L"unknown";
	}

	/**
	 * @brief Tells the admin socket and the window about a chat message.
	 * @param from Who sends it.
	 * @param to Who gets it.
	 * @param text The message.
	 */
	static void SendChatEvent(CHAT_ID from, CHAT_ID to, const std::wstring& text)
	{
		using Kind = Window::ChatMessage::Kind;

		std::wstring type;
		Window::ChatMessage message;
		switch (to.iId)
		{
			case SpecialChatIds::UNIVERSE:
				type = L"universe";
				message = {Kind::Universe, L"everyone"};
				break;
			case SpecialChatIds::GROUP:
				type = std::format(L"group grpidto={}", Players.GetGroupID(from.iId));
				message = {Kind::Private, L"the group"};
				break;
			case SpecialChatIds::SYSTEM:
				type = L"system";
				message = {Kind::System, Hk::Client::GetPlayerSystem(from.iId).value_or(L"the system")};
				break;
			case SpecialChatIds::LOCAL:
				type = L"local";
				message = {Kind::Local, L"ships nearby"};
				break;
			default:
				type = std::format(L"player to={} idto={}", GetNameForEvent(to.iId), to.iId);
				message = {Kind::Private, GetNameForEvent(to.iId)};
		}

		message.from = GetNameForEvent(from.iId);
		message.text = text;
		Window::ShowChat(message);
		ProcessEvent(std::format(L"chat from={} id={} type={} text={}", GetNameForEvent(from.iId), from.iId, type, text));
	}

	/**
	 * @brief Checks whether a message starts with one of the texts in the settings that keep it out of the chat.
	 * @param text The message.
	 * @return True if that is the case.
	 */
	static bool HasSuppressedPrefix(const std::wstring& text)
	{
		const std::wstring lowerText = ToLower(text);
		return std::ranges::any_of(
		    FLHookConfig::GetConst()->general.chatSuppressList, [&](const std::wstring& prefix) { return lowerText.starts_with(prefix); });
	}

	/**
	 * @brief Runs a message if it is a command, and changes who gets it if the settings say so.
	 * @param from Who sends it.
	 * @param size The number of bytes.
	 * @param rdlReader The message.
	 * @param to Who gets it.
	 * @return False if the message must not be sent.
	 */
	static bool BeforeSubmitChat(CHAT_ID from, ulong size, void const* rdlReader, CHAT_ID& to, int)
	{
		TRY_HOOK
		{
			const auto& messages = FLHookConfig::GetConst()->messages;

			// This is no message. Somebody joins or leaves the group.
			if (to.iId == SpecialChatIds::GROUP_EVENT)
				return true;

			// There is no such recipient. The server could crash.
			if (to.iId > SpecialChatIds::GROUP_EVENT || to.iId > SpecialChatIds::PLAYER_MAX && to.iId < SpecialChatIds::SPECIAL_BASE)
				return false;

			chatData->client = from.iId;
			if (from.iId == SpecialChatIds::CONSOLE)
				chatData->characterName = L"CONSOLE";
			else if (const auto character = Hk::Client::GetCharacterNameByID(from.iId); character.has_value())
				chatData->characterName = character.value();
			else
			{
				// Commands and events need a character
				chatData->characterName = L"";
				return true;
			}

			const std::wstring text = Hk::Message::ReadChatText(rdlReader, size);

			if (from.iId != SpecialChatIds::CONSOLE && !IsUniverseAllowed(text, to))
			{
				PrintUserCmdText(from.iId, L"You can't write to the whole universe on this server.");
				return false;
			}

			// The game sends normal chat to the system. The settings can change that, and with /s the player can still write to the system.
			if (to.iId == SpecialChatIds::SYSTEM)
				to.iId = Hk::Message::GetNormalRecipient(from.iId);

			bool recipientChosen = false;
			if (text[0] == '/')
			{
				if (UserCmdProcess(from.iId, text))
				{
					EchoCommand(from.iId, text);
					return false;
				}
				recipientChosen = ChooseRecipient(text, to);
			}
			else if (IsAdminCommand(text) && ProcessAdminCommand(from.iId, text))
				return false;

			SendChatEvent(from, to, text);

			// What looks like a command but is none
			if (text[0] == '/' || IsAdminCommand(text))
			{
				EchoCommand(from.iId, text);
				if (messages.suppressInvalidCommands && !recipientChosen)
				{
					PrintUserCmdText(from.iId, std::format(L"There is no command {}. Type /help to see all commands.", text.substr(0, text.find(L' '))));
					return false;
				}
			}

			if (HasSuppressedPrefix(text))
				return false;
		}
		CATCH_HOOK({})

		return true;
	}

	/** @brief Called when a player sends a chat message. */
	void __stdcall SubmitChat(CHAT_ID from, ulong size, void const* rdlReader, CHAT_ID to, int unknown1)
	{
		LOG_CALL(from.iId, size, to.iId);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SubmitChat, from.iId, size, rdlReader, to.iId, unknown1);
		// If a plugin stops a message, then it is not carried out as a command either
		if (skip || !BeforeSubmitChat(from, size, rdlReader, to, unknown1))
			return;
		chatData->inSubmitChat = true;
		CALL_SERVER(Server.SubmitChat(from, size, rdlReader, to, unknown1));
		chatData->inSubmitChat = false;
		CallPluginsAfter(HookedCall::IServerImpl__SubmitChat, from.iId, size, rdlReader, to.iId, unknown1);
	}
} // namespace IServerImplHook
