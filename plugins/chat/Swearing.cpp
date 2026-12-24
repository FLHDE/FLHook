#include "Chat.h"

namespace Plugins::Chat
{
	static void BanForSwearing(ClientId client, const std::wstring& message)
	{
		const auto& settings = global->config->swearing;
		const std::wstring name = ToWChar(Players.GetActiveCharacterName(client));
		AddLog(LogType::Kick,
		    LogLevel::Info,
		    wstos(std::format(L"Swearing tempban on {} ({}) reason='{}'", name, Hk::Client::GetAccountIdByClientID(client), message)));

		TempBanManager::i()->AddTempBan(client, settings.banDuration, std::format(L"Swearing tempban for {} minutes.", settings.banDuration));

		if (settings.messageRange > 0.0f)
		{
			auto announcement = ReplaceStr(settings.message, L"%time", GetTimeString(FLHookConfig::i()->general.localTime));
			announcement = ReplaceStr(announcement, L"%player", name);
			PrintLocalUserCmdText(client, announcement, settings.messageRange);
		}
	}

	/** @ingroup Chat
	 * @brief Warns players who swear, and bans them the third time. Returns whether the message must not be sent. The message is in small letters.
	 */
	bool CheckSwearing(ClientId client, const std::wstring& message)
	{
		const auto isInMessage = [&message](const std::wstring& word) {
			return !word.empty() && message.find(ToLower(word)) != std::wstring::npos;
		};
		if (std::ranges::none_of(global->config->swearing.words, isInMessage))
			return false;

		PrintUserCmdText(client, L"This is an automated message.");
		PrintUserCmdText(client, L"Please do not swear or you may be sanctioned.");

		if (++global->info[client].swearWordWarnings > 2)
			BanForSwearing(client, message);
		return true;
	}
} // namespace Plugins::Chat
