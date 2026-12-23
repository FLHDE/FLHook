#pragma once
#include "Global.hpp"

// Functions of the namespace Hk that only FLHook itself uses. Those for plugins are in include/FLHook/Helpers.

namespace Hk
{
	namespace Ini
	{
		// Ini processing functions
		void CharacterClearClientInfo(ClientId client);
		//! The [flhook] section for the character file
		std::string GetSavedLines(ClientId client);
		void CharacterSelect(CHARACTER_ID const charId, ClientId client);
	} // namespace Ini

	namespace Message
	{
		bool IsIgnored(ClientId client, const std::wstring& sender, bool isPrivate);
		std::wstring GetChatFormat(ClientId client);
	} // namespace Message

	namespace Personalities
	{
		void LoadPersonalities();
	}

	namespace Client
	{
		uint ExtractClientID(const std::variant<uint, std::wstring>& player);
		cpp::result<CAccount*, Error> ExtractAccount(const std::variant<uint, std::wstring>& player);
	} // namespace Client
} // namespace Hk
