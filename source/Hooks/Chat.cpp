#include "Hooks/Interface.hpp"

namespace IServerImplHook
{
	CInGame g_Admin;
	const std::unique_ptr<SubmitData> chatData = std::make_unique<SubmitData>();

	static bool SubmitChat__Inner(CHAT_ID cidFrom, ulong size, void const* rdlReader, CHAT_ID& cidTo, int)
	{
		TRY_HOOK
		{
			const auto* config = FLHookConfig::i();

			// Group join/leave commands are not parsed
			if (cidTo.iId == SpecialChatIds::GROUP_EVENT)
				return true;

			// Anything outside normal bounds is aborted to prevent crashes
			if (cidTo.iId > SpecialChatIds::GROUP_EVENT || cidTo.iId > SpecialChatIds::PLAYER_MAX && cidTo.iId < SpecialChatIds::SPECIAL_BASE)
				return false;

			if (cidFrom.iId == 0)
			{
				chatData->characterName = L"CONSOLE";
			}
			else if (Hk::Client::IsValidClientID(cidFrom.iId))
			{
				chatData->characterName = Hk::Client::GetCharacterNameByID(cidFrom.iId).value();
			}
			else
			{
				chatData->characterName = L"";
			}

			// extract text from rdlReader
			BinaryRDLReader rdl;
			std::wstring buffer;
			buffer.resize(size);
			uint iRet1;
			rdl.extract_text_from_buffer((unsigned short*)buffer.data(), buffer.size(), iRet1, (const char*)rdlReader, size);
			std::erase(buffer, '\0');

			// if this is a message in system chat then convert it to local unless
			// explicitly overriden by the player using /s.
			if (config->messages.defaultLocalChat && cidTo.iId == SpecialChatIds::SYSTEM)
			{
				cidTo.iId = SpecialChatIds::LOCAL;
			}

			// fix flserver commands and change chat to id so that event logging is accurate.
			bool foundCommand = false;
			if (buffer[0] == '/')
			{
				if (UserCmd_Process(cidFrom.iId, buffer))
				{
					if (FLHookConfig::c()->messages.echoCommands)
					{
						const std::wstring xml =
						    L"<TRA data=\"" + FLHookConfig::c()->messages.msgStyle.msgEchoStyle + L"\" mask=\"-1\"/><TEXT>" + XMLText(buffer) + L"</TEXT>";
						Hk::Message::FMsg(cidFrom.iId, xml);
					}

					return false;
				}

				if (buffer.length() == 2 || buffer[2] == ' ')
				{
					if (buffer[1] == 'g')
					{
						foundCommand = true;
						cidTo.iId = SpecialChatIds::GROUP;
					}
					else if (buffer[1] == 's')
					{
						foundCommand = true;
						cidTo.iId = SpecialChatIds::SYSTEM;
					}
					else if (buffer[1] == 'l')
					{
						foundCommand = true;
						cidTo.iId = SpecialChatIds::LOCAL;
					}
				}
			}
			else if (buffer[0] == '.')
			{
				const CAccount* acc = Players.FindAccountFromClientID(cidFrom.iId);
				std::wstring accDirname = Hk::Client::GetAccountDirName(acc);
				std::string adminFile = CoreGlobals::c()->accPath + wstos(accDirname) + "\\flhookadmin.ini";
				WIN32_FIND_DATA fd;
				HANDLE hFind = FindFirstFile(adminFile.c_str(), &fd);
				if (hFind != INVALID_HANDLE_VALUE)
				{
					if (FLHookConfig::c()->messages.echoCommands)
					{
						const std::wstring XML =
						    L"<TRA data=\"" + FLHookConfig::c()->messages.msgStyle.msgEchoStyle + L"\" mask=\"-1\"/><TEXT>" + XMLText(buffer) + L"</TEXT>";
						Hk::Message::FMsg(cidFrom.iId, XML);
					}

					FindClose(hFind);
					g_Admin.ReadRights(adminFile);
					g_Admin.client = cidFrom.iId;
					g_Admin.wscAdminName = ToWChar(Players.GetActiveCharacterName(cidFrom.iId));
					g_Admin.ExecuteCommandString(buffer.data() + 1);
					return false;
				}
			}

			std::wstring eventString;
			eventString.reserve(256);
			eventString = L"chat";
			eventString += L" from=";
			if (cidFrom.iId == SpecialChatIds::CONSOLE)
				eventString += L"console";
			else
			{
				const auto* fromName = ToWChar(Players.GetActiveCharacterName(cidFrom.iId));
				if (!fromName)
					eventString += L"unknown";
				else
					eventString += fromName;
			}

			eventString += L" id=";
			eventString += std::to_wstring(cidFrom.iId);

			eventString += L" type=";
			if (cidTo.iId == SpecialChatIds::UNIVERSE)
				eventString += L"universe";
			else if (cidTo.iId == SpecialChatIds::GROUP)
			{
				eventString += L"group";
				eventString += L" grpidto=";
				eventString += std::to_wstring(Players.GetGroupID(cidFrom.iId));
			}
			else if (cidTo.iId == SpecialChatIds::SYSTEM)
				eventString += L"system";
			else if (cidTo.iId == SpecialChatIds::LOCAL)
				eventString += L"local";
			else
			{
				eventString += L"player";
				eventString += L" to=";

				if (cidTo.iId == SpecialChatIds::CONSOLE)
					eventString += L"console";
				else
				{
					const auto* toName = ToWChar(Players.GetActiveCharacterName(cidTo.iId));
					if (!toName)
						eventString += L"unknown";
					else
						eventString += toName;
				}

				eventString += L" idto=";
				eventString += std::to_wstring(cidTo.iId);
			}

			eventString += L" text=";
			eventString += buffer;
			ProcessEvent(eventString);

			// check if chat should be suppressed for in-built command prefixes
			if (buffer[0] == L'/' || buffer[0] == L'.')
			{
				if (FLHookConfig::c()->messages.echoCommands)
				{
					const std::wstring XML =
					    L"<TRA data=\"" + FLHookConfig::c()->messages.msgStyle.msgEchoStyle + L"\" mask=\"-1\"/><TEXT>" + XMLText(buffer) + L"</TEXT>";
					Hk::Message::FMsg(cidFrom.iId, XML);
				}

				if (config->messages.suppressInvalidCommands && !foundCommand)
				{
					return false;
				}
			}

			// Check if any other custom prefixes have been added
			if (!config->general.chatSuppressList.empty())
			{
				auto lcBuffer = ToLower(buffer);
				for (const auto& chat : config->general.chatSuppressList)
				{
					if (lcBuffer.rfind(chat, 0) == 0)
						return false;
				}
			}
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
