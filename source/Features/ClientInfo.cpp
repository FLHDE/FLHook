#include "Global.hpp"

std::array<CLIENT_INFO, MaxClientId + 1> ClientInfo;

void ClearClientInfo(ClientId client)
{
	auto* info = &ClientInfo[client];

	info->dieMsg = DIEMSG_ALL;
	info->ship = 0;
	info->shipOld = 0;
	info->tmSpawnTime = 0;
	info->lstMoneyFix.clear();
	info->iTradePartner = 0;
	info->iBaseEnterTime = 0;
	info->iCharMenuEnterTime = 0;
	info->bCruiseActivated = false;
	info->tmKickTime = 0;
	info->iLastExitedBaseId = 0;
	info->bDisconnected = false;
	info->bCharSelected = false;
	info->tmF1Time = 0;
	info->tmF1TimeDisconnect = 0;

	DamageList dmg;
	info->dmgLast = dmg;
	info->dieMsgSize = CS_DEFAULT;
	info->chatSize = CS_DEFAULT;
	info->chatStyle = CST_DEFAULT;

	info->lstIgnore.clear();
	info->wscHostname = L"";
	info->bEngineKilled = false;
	info->bThrusterActivated = false;
	info->bTradelane = false;
	info->iGroupId = 0;

	info->bSpawnProtected = false;

	// Reset the dmg list if this client was the inflictor
	for (auto& i : ClientInfo)
	{
		if (i.dmgLast.inflictorPlayerId == client)
			i.dmgLast = dmg;
	}

	Hk::Ini::CharacterClearClientInfo(client);

	CallPluginsAfter(HookedCall::FLHook__ClearClientInfo, client);
}

void LoadUserSettings(ClientId client)
{
	auto* info = &ClientInfo[client];

	CAccount const* acc = Players.FindAccountFromClientID(client);
	std::wstring dir = Hk::Client::GetAccountDirName(acc);
	std::string scUserFile = CoreGlobals::c()->accPath + wstos(dir) + "\\flhookuser.ini";

	// read diemsg settings
	info->dieMsg = (DIEMSGTYPE)IniGetI(scUserFile, "settings", "DieMsg", DIEMSG_ALL);
	info->dieMsgSize = (CHATSIZE)IniGetI(scUserFile, "settings", "DieMsgSize", CS_DEFAULT);

	// read chatstyle settings
	info->chatSize = (CHATSIZE)IniGetI(scUserFile, "settings", "ChatSize", CS_DEFAULT);
	info->chatStyle = (CHATSTYLE)IniGetI(scUserFile, "settings", "ChatStyle", CST_DEFAULT);

	// read ignorelist
	info->lstIgnore.clear();
	for (int i = 1;; i++)
	{
		std::wstring wscIgnore = IniGetWS(scUserFile, "IgnoreList", std::to_string(i), L"");
		if (wscIgnore.empty())
			break;

		IGNORE_INFO ii;
		ii.character = GetParam(wscIgnore, ' ', 0);
		ii.wscFlags = GetParam(wscIgnore, ' ', 1);
		info->lstIgnore.push_back(ii);
	}
}
