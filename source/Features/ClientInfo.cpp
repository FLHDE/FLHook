#include "Features/ClientInfo.hpp"
#include "Helpers/Helpers.hpp"

std::array<CLIENT_INFO, MAX_CLIENT_ID + 1> ClientInfo;

void ClearClientInfo(ClientId client)
{
	auto* info = &ClientInfo[client];

	info->deathMessages = DIEMSG_ALL;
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
	info->deathMessageSize = CS_DEFAULT;
	info->chatSize = CS_DEFAULT;
	info->chatStyle = CST_DEFAULT;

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

void LoadUserSettings(ClientId client)
{
	auto* info = &ClientInfo[client];

	const std::string settingsFile = Hk::Client::GetSettingsFile(Players.FindAccountFromClientID(client));

	info->deathMessages = (DIEMSGTYPE)IniGetI(settingsFile, "settings", "DieMsg", DIEMSG_ALL);
	info->deathMessageSize = (CHATSIZE)IniGetI(settingsFile, "settings", "DieMsgSize", CS_DEFAULT);

	info->chatSize = (CHATSIZE)IniGetI(settingsFile, "settings", "ChatSize", CS_DEFAULT);
	info->chatStyle = (CHATSTYLE)IniGetI(settingsFile, "settings", "ChatStyle", CST_DEFAULT);

	info->ignoreList.clear();
	for (int i = 1;; i++)
	{
		std::wstring entry = IniGetWS(settingsFile, "IgnoreList", std::to_string(i), L"");
		if (entry.empty())
			break;

		IGNORE_INFO ignore;
		ignore.character = GetParam(entry, ' ', 0);
		ignore.flags = GetParam(entry, ' ', 1);
		info->ignoreList.push_back(ignore);
	}
}
