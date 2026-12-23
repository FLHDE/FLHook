#include "Hooks/Engine/Engine.hpp"
#include "Helpers/Helpers.hpp"

_RCSendChatMsg RCSendChatMsg;

/**************************************************************************************************************
called when chat-text is being sent to a player, we reformat it(/set chatfont)
**************************************************************************************************************/

#pragma warning(push)
#pragma warning(disable : 4731) // popad changes a register that the compiler uses, but only back to what it was
void __stdcall IEngineHook::SendChat(ClientId client, ClientId clientTo, uint size, void* rdl)
{
	CallPluginsBefore(HookedCall::IChat__SendChat, client, clientTo, size, rdl);

	TRY_HOOK
	{
		if (IServerImplHook::chatData->inSubmitChat && (clientTo != 0x10004))
		{
			const std::wstring buffer = Hk::Message::ReadChatText(rdl, size);
			const std::wstring sender = IServerImplHook::chatData->characterName;
			const int spaceAfterColonOffset = buffer[sender.length() + 1] == ' ' ? sender.length() + 2 : 0;
			const std::wstring text = buffer.substr(spaceAfterColonOffset, buffer.length() - spaceAfterColonOffset);

			const bool isSpecialChat = clientTo & 0x10000; // universe, system, local or group
			if ((clientTo & 0xFFFF) != 0 && Hk::Message::IsIgnored(client, sender, !isSpecialChat))
				return;

			const std::wstring traDataFormat = Hk::Message::GetChatFormat(client);
			const bool toSystem = CoreGlobals::c()->messageSystem; // an admin wrote to a system
			const std::wstring traDataSenderColor = toSystem || CoreGlobals::c()->messageUniverse ? L"00FF00" : L"FFFFFF";

			std::wstring traDataColor = L"19BD3A"; // pm chat color
			if (clientTo == 0x10000 || clientTo == 0)
				traDataColor = L"FFFFFF"; // universe chat color, also for the console
			else if (clientTo == 0x10003)
				traDataColor = L"FF7BFF"; // group chat
			else if (clientTo == 0x10002)
				traDataColor = L"FF8F40"; // local chat color
			else if (isSpecialChat || toSystem)
				traDataColor = L"E6C684"; // system chat color

			std::wstringstream wos;
			wos << L"<TRA data=\"0x" << traDataSenderColor + traDataFormat << L"\" mask=\"-1\"/><TEXT>"
			    << XMLText(sender) << L": </TEXT>" << L"<TRA data =\"0x" << traDataColor + traDataFormat
			    << L"\" mask=\"-1\"/>" << "<TEXT>" << XMLText(text) + L"</TEXT>";

			Hk::Message::FMsg(client, wos.str());
		}
		else
		{
			uint sz = size;
			__asm {
                pushad
                push [rdl]
                push [sz]
                push [clientTo]
                push [client]
                mov ecx, [Client]
                add ecx, 4
                call [RCSendChatMsg]
                popad
			}
		}
	}
	CATCH_HOOK({})
}
#pragma warning(pop)
