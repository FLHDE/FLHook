#include "Features/ClientInfo.hpp"
#include "Helpers/Helpers.hpp"

std::array<ClientData, MAX_CLIENT_ID + 1> ClientInfo;

/** @brief Forgets everything about a player, because the next one gets the same client ID. */
void ClearClientInfo(ClientId client)
{
	ClientInfo[client] = {.connects = ClientInfo[client].connects};

	// The next player with this ID has not damaged anyone yet
	for (auto& i : ClientInfo)
	{
		if (i.lastDamage.inflictorPlayerId == client)
			i.lastDamage = {};
	}

	Hk::Ini::CharacterClearClientInfo(client);

	CallPluginsAfter(HookedCall::FLHook__ClearClientInfo, client);
}

/**
 * @brief Reads something that a player has chosen from their settings.
 * @param settingsFile The file with the settings of the player.
 * @param key The name of the setting.
 * @param defaultValue What is used if the player has not chosen anything.
 * @return The choice.
 */
template<typename T>
static T ReadChoice(const std::string& settingsFile, const std::string& key, T defaultValue)
{
	return static_cast<T>(IniGetI(settingsFile, "settings", key, static_cast<int>(defaultValue)));
}

/** @brief Loads what a player has set with commands like /set and /ignore. */
void LoadUserSettings(ClientId client)
{
	auto* info = &ClientInfo[client];

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));

	info->deathMessages = ReadChoice(settingsFile, "DieMsg", ShownDeathMessages::All);
	info->deathMessageSize = ReadChoice(settingsFile, "DieMsgSize", ChatSize::Default);

	info->chatSize = ReadChoice(settingsFile, "ChatSize", ChatSize::Default);
	info->chatStyle = ReadChoice(settingsFile, "ChatStyle", ChatStyle::Default);
	info->readsUniverseChat = ReadChoice(settingsFile, "UniverseChat", true);

	info->ignoreList.clear();
	for (int i = 1;; i++)
	{
		std::wstring entry = IniGetWS(settingsFile, "IgnoreList", std::to_string(i), L"");
		if (entry.empty())
			break;

		IgnoreInfo ignore;
		ignore.character = GetParam(entry, ' ', 0);
		ignore.flags = GetParam(entry, ' ', 1);
		info->ignoreList.push_back(ignore);
	}
}
