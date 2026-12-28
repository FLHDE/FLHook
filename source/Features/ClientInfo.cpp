#include "Features/ClientInfo.hpp"
#include "Helpers/Helpers.hpp"

std::array<ClientData, MAX_CLIENT_ID + 1> ClientInfo;

void ClearClientInfo(ClientId client)
{
	auto* info = &ClientInfo[client];

	info->deathMessages = ShownDeathMessages::All;
	info->ship = 0;
	info->spawnTime = 0;
	info->moneyFixes.clear();
	info->tradePartner = 0;
	info->baseEnterTime = 0;
	info->characterMenuEnterTime = 0;
	info->isCruiseActive = false;
	info->kickTime = 0;
	info->lastExitedBaseId = 0;
	info->isDisconnected = false;
	info->wasInCharacterMenu = false;
	info->f1Time = 0;
	info->f1DisconnectTime = 0;

	DamageList damage;
	info->lastDamage = damage;
	info->deathMessageSize = ChatSize::Default;
	info->chatSize = ChatSize::Default;
	info->chatStyle = ChatStyle::Default;

	info->ignoreList.clear();
	info->hostName = L"";
	info->isEngineKilled = false;
	info->isThrusterActive = false;
	info->isInTradelane = false;
	info->groupId = 0;

	info->isSpawnProtected = false;

	// The next player with this ID has not damaged anyone yet
	for (auto& i : ClientInfo)
	{
		if (i.lastDamage.inflictorPlayerId == client)
			i.lastDamage = damage;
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

void LoadUserSettings(ClientId client)
{
	auto* info = &ClientInfo[client];

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));

	info->deathMessages = ReadChoice(settingsFile, "DieMsg", ShownDeathMessages::All);
	info->deathMessageSize = ReadChoice(settingsFile, "DieMsgSize", ChatSize::Default);

	info->chatSize = ReadChoice(settingsFile, "ChatSize", ChatSize::Default);
	info->chatStyle = ReadChoice(settingsFile, "ChatStyle", ChatStyle::Default);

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
