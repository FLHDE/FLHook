#include "Hooks/Engine/Engine.hpp"
#include "Helpers/Helpers.hpp"

SendChatMsgFunction RCSendChatMsg;

/** @brief Sends a text to a player without looking at it again. */
void IEngineHook::SendChatPacket(ClientId client, ClientId clientTo, uint size, const void* rdl)
{
	CallMember<void>(RCSendChatMsg, reinterpret_cast<char*>(&Client) + 4, client, clientTo, size, rdl);
}

/** @brief Replaces the function that sends a chat message to a player. */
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
			const bool toSystem = CoreGlobals::GetConst()->messageSystem; // an admin wrote to a system
			const std::wstring traDataSenderColor = toSystem || CoreGlobals::GetConst()->messageUniverse ? L"00FF00" : L"FFFFFF";

			std::wstring traDataColor = L"19BD3A"; // private messages
			if (clientTo == 0x10000 || clientTo == 0)
				traDataColor = L"FFFFFF"; // to everyone, and from the console
			else if (clientTo == 0x10003)
				traDataColor = L"FF7BFF"; // to the group
			else if (clientTo == 0x10002)
				traDataColor = L"FF8F40"; // to players nearby
			else if (isSpecialChat || toSystem)
				traDataColor = L"E6C684"; // to the system

			std::wstringstream stream;
			stream << L"<TRA data=\"0x" << traDataSenderColor + traDataFormat << L"\" mask=\"-1\"/><TEXT>" << XMLText(sender) << L": </TEXT>"
			       << L"<TRA data =\"0x" << traDataColor + traDataFormat << L"\" mask=\"-1\"/>" << "<TEXT>" << XMLText(text) + L"</TEXT>";

			Hk::Message::FMsg(client, stream.str());
		}
		else
		{
			SendChatPacket(client, clientTo, size, rdl);
		}
	}
	CATCH_HOOK({})
}
