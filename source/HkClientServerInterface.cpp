#include "Global.hpp"
#include "Features/Mail.hpp"
#include "Features/TempBan.hpp"

#include <random>

void IClientImpl__Startup__Inner(uint, uint)
{
	// load the universe directly before the server becomes internet accessible
	CoreGlobals::i()->allBases.clear();
	Universe::IBase* base = Universe::GetFirstBase();
	while (base)
	{
		BaseInfo bi;
		bi.bDestroyed = false;
		bi.iObjectId = base->lSpaceObjId;
		char const* szBaseName = "";
		__asm {
            pushad
            mov ecx, [base]
            mov eax, [base]
            mov eax, [eax]
            call [eax+4]
            mov [szBaseName], eax
            popad
		}

		bi.scBasename = szBaseName;
		bi.baseId = CreateID(szBaseName);
		CoreGlobals::i()->allBases.push_back(bi);
		pub::System::LoadSystem(base->systemId);

		base = Universe::GetNextBase();
	}
}

// Doesn't call a Client method, so we need a custom hook
bool IClientImpl::DispatchMsgs()
{
	cdpServer->DispatchMsgs(); // calls IServerImpl functions, which also call
	                           // IClientImpl functions
	return true;
}

namespace IServerImplHook
{
	Timer g_Timers[] = {
	    {ProcessPendingCommands, 50},
	    {TimerCheckKick, 1000},
	    {TimerNPCAndF1Check, 50},
	    {TimerCheckResolveResults, 0},
	    {TimerTempBanCheck, 15000},
	};

	void Update__Inner()
	{
		static bool firstTime = true;
		if (firstTime)
		{
			FLHookInit();
			firstTime = false;
		}

		const auto currentTime = Hk::Time::GetUnixMiliseconds();
		for (auto& timer : g_Timers)
		{
			// This one isn't actually in seconds, but the plugins should be
			if ((currentTime - timer.lastTime) >= timer.intervalInSeconds)
			{
				timer.lastTime = currentTime;
				timer.func();
			}
		}

		for (std::shared_ptr<PluginData> plugin : PluginManager::ir())
		{
			if (!plugin->timers)
				continue;

			for (auto& timer : *plugin->timers)
			{
				if ((currentTime - timer.lastTime) < (timer.intervalInSeconds * 1000))
					continue;

				timer.lastTime = currentTime;
				TRY_HOOK
				{
					timer.func();
				}
				CATCH_HOOK({ AddLog(LogType::Normal, LogLevel::Err, std::format("Exception in a timer of plugin '{}'", plugin->name)); })
			}
		}

		auto globals = CoreGlobals::i();
		char* data;
		memcpy(&data, g_FLServerDataPtr + 0x40, 4);
		memcpy(&globals->serverLoadInMs, data + 0x204, 4);
		memcpy(&globals->playerCount, data + 0x208, 4);
	}

	CInGame g_Admin;
	const std::unique_ptr<SubmitData> chatData = std::make_unique<SubmitData>();

	bool SubmitChat__Inner(CHAT_ID cidFrom, ulong size, void const* rdlReader, CHAT_ID& cidTo, int)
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

	void PlayerLaunch__Inner(uint shipId, ClientId client)
	{
		TRY_HOOK
		{
			ClientInfo[client].ship = shipId;
			ClientInfo[client].bCruiseActivated = false;
			ClientInfo[client].bThrusterActivated = false;
			ClientInfo[client].bEngineKilled = false;
			ClientInfo[client].bTradelane = false;

			// adjust cash, this is necessary when cash was added while use was in
			// charmenu/had other char selected
			std::wstring charName = ToLower(ToWChar(Players.GetActiveCharacterName(client)));
			for (const auto& i : ClientInfo[client].lstMoneyFix)
			{
				if (i.character == charName)
				{
					Hk::Player::AddCash(charName, i.uAmount);
					ClientInfo[client].lstMoneyFix.remove(i);
					break;
				}
			}
		}
		CATCH_HOOK({})
	}

	void PlayerLaunch__InnerAfter([[maybe_unused]] uint shipId, ClientId client)
	{
		TRY_HOOK
		{
			if (!ClientInfo[client].iLastExitedBaseId)
			{
				ClientInfo[client].iLastExitedBaseId = 1;

				// event
				ProcessEvent(std::format(L"spawn char={} id={} system={}",
				    ToWCharSafe(Players.GetActiveCharacterName(client)),
				    client,
				    Hk::Client::GetPlayerSystem(client).value()));
			}
		}
		CATCH_HOOK({})
	}

	void SPMunitionCollision__Inner(const SSPMunitionCollisionInfo& mci, uint)
	{
		TRY_HOOK
		{
			const auto isClient = Hk::Client::GetClientIdByShip(mci.dwTargetShip);
			if (isClient.has_value())
				CoreGlobals::i()->damageToClientId = isClient.value();
		}
		CATCH_HOOK({})
	}

	bool SPObjUpdate__Inner(const SSPObjUpdateInfo& ui, ClientId client)
	{
		// NAN check
		if (isnan(ui.vPos.x) || isnan(ui.vPos.y) || isnan(ui.vPos.z) || isnan(ui.vDir.w) || isnan(ui.vDir.x) || isnan(ui.vDir.y) || 
			isnan(ui.vDir.z) || isnan(ui.fThrottle))
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("NAN found in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		// Denormalized check
		if (float n = ui.vDir.w * ui.vDir.w + ui.vDir.x * ui.vDir.x + ui.vDir.y * ui.vDir.y + ui.vDir.z * ui.vDir.z; n > 1.21f || n < 0.81f)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Non-normalized quaternion found in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		// Far check
		if (abs(ui.vPos.x) > 1e7f || abs(ui.vPos.y) > 1e7f || abs(ui.vPos.z) > 1e7f)
		{
			AddLog(LogType::Normal, LogLevel::Err, std::format("Ship position out of bounds in SPObjUpdate for id={}", client));
			Hk::Player::Kick(client);
			return false;
		}

		return true;
	}

	void LaunchComplete__Inner(uint, uint shipId) {TRY_HOOK {ClientId client = Hk::Client::GetClientIdByShip(shipId).value();
	if (client)
	{
		ClientInfo[client].tmSpawnTime = Hk::Time::GetUnixMiliseconds(); // save for anti-dockkill
		                                             // is there spawnprotection?
		if (FLHookConfig::i()->general.antiDockKill > 0)
			ClientInfo[client].bSpawnProtected = true;
		else
			ClientInfo[client].bSpawnProtected = false;
	}

	// event
	ProcessEvent(std::format(L"launch char={} id={} base={} system={}", ToWCharSafe(Players.GetActiveCharacterName(client)), client,
	    Hk::Client::GetBaseNickByID(ClientInfo[client].iLastExitedBaseId).value(), Hk::Client::GetPlayerSystem(client).value()));
} // namespace IServerImplHook
CATCH_HOOK({})
}

std::wstring g_CharBefore;
bool CharacterSelect__Inner(const CHARACTER_ID& cid, ClientId client)
{
	try
	{
		const wchar_t* charName = ToWChar(Players.GetActiveCharacterName(client));
		g_CharBefore = charName ? ToWChar(Players.GetActiveCharacterName(client)) : L"";
		ClientInfo[client].iLastExitedBaseId = 0;
		ClientInfo[client].iTradePartner = 0;
		ClientInfo[client].iGroupId = Players.GetGroupID(client);
	}
	catch (...)
	{
		AddKickLog(client, "Corrupt character file?");
		Hk::Player::Kick(client);
		return false;
	}

	Hk::Ini::CharacterSelect(cid, client);
	return true;
}

void CharacterSelect__InnerAfter(const CHARACTER_ID& cId, unsigned int client)
{
	TRY_HOOK
	{
		std::wstring charName = ToWChar(Players.GetActiveCharacterName(client));

		if (g_CharBefore.compare(charName) != 0)
		{
			LoadUserCharSettings(client);

			if (FLHookConfig::i()->userCommands.userCmdHelp)
				PrintUserCmdText(client,
				    L"To get a list of available commands, type "
				    L"\"/help\" in chat.");

			int iHold;
			auto lstCargo = Hk::Player::EnumCargo(client, iHold);
			if (lstCargo.has_error())
			{
				Hk::Player::Kick(client);
				return;
			}
			for (const auto& cargo : lstCargo.value())
			{
				if (cargo.iCount < 0)
				{
					AddCheaterLog(charName, "Negative good-count, likely to have cheated in the past");

					Hk::Message::MsgU(std::format(L"Possible cheating detected ({})", charName.c_str()));
					Hk::Player::Ban(client, true);
					Hk::Player::Kick(client);
					return;
				}
			}

			// The server has just taken the player out of the group. This fails if there was no group or nobody is left in it.
			if (FLHookConfig::i()->general.persistGroup)
				Hk::Player::AddToGroup(client, ClientInfo[client].iGroupId);

			// event
			CAccount* acc = Players.FindAccountFromClientID(client);
			std::wstring dir = Hk::Client::GetAccountDirName(acc);
			auto pi = Hk::Admin::GetPlayerInfo(client, false);
			ProcessEvent(std::format(L"login char={} accountdirname={} id={} ip={}", charName, dir, client, pi.value().wscIP));

			MailManager::i()->SendMailNotification(client);

			// Assign their random formation id.
			// Numbers are between 0-20 (inclusive)
			// Formations are between 1-29 (inclusive)
			std::random_device dev;
			std::mt19937 rng(dev());
			std::uniform_int_distribution<std::mt19937::result_type> distNum(1, 20);
			const auto* conf = FLHookConfig::c();
			std::uniform_int_distribution<std::mt19937::result_type> distForm(0, conf->callsign.allowedFormations.size() - 1);

			auto& ci = ClientInfo[client];

			ci.formationNumber1 = distNum(rng);
			ci.formationNumber2 = distNum(rng);
			ci.formationTag = conf->callsign.allowedFormations[distForm(rng)];
		}
	}
	CATCH_HOOK({})
}

void BaseEnter__Inner(uint baseId, ClientId client)
{
}

void BaseEnter__InnerAfter(uint baseId, ClientId client)
{
	TRY_HOOK
	{
		// adjust cash, this is necessary when cash was added while use was in
		// charmenu/had other char selected
		std::wstring charName = ToLower(ToWChar(Players.GetActiveCharacterName(client)));
		for (const auto& i : ClientInfo[client].lstMoneyFix)
		{
			if (i.character == charName)
			{
				Hk::Player::AddCash(charName, i.uAmount);
				ClientInfo[client].lstMoneyFix.remove(i);
				break;
			}
		}

		// anti base-idle
		ClientInfo[client].iBaseEnterTime = static_cast<uint>(time(0));

		// event
		ProcessEvent(std::format(L"baseenter char={} id={} base={} system={}",
		    ToWCharSafe(Players.GetActiveCharacterName(client)),
		    client,
		    Hk::Client::GetBaseNickByID(baseId).value(),
		    Hk::Client::GetPlayerSystem(client).value()));

		// print to log if the char has too much money
		if (const wchar_t* wszCharname = (const wchar_t*)Players.GetActiveCharacterName(client); wszCharname)
		{
			// Pass the character name, not the client id, to preserve the
			// original code path: with a name, ExtractClientID resolves it
			// and skips SaveChar when the name can't be mapped to a client.
			const std::wstring charname = wszCharname;
			if (const auto value = Hk::Player::GetShipValue(charname); value.has_value()
			 && value.value() > 2100000000)
			{
				AddLog(LogType::Normal, LogLevel::Err, std::format("Possible corrupt ship charname={} asset_value={}", wstos(charname), value.value()));
			}
		}
	}
	CATCH_HOOK({})
}

void BaseExit__Inner(uint baseId, ClientId client)
{
	TRY_HOOK
	{
		ClientInfo[client].iBaseEnterTime = 0;
		ClientInfo[client].iLastExitedBaseId = baseId;
	}
	CATCH_HOOK({})
}

void BaseExit__InnerAfter(uint baseId, ClientId client)
{
	TRY_HOOK
	{
		ProcessEvent(std::format(L"baseexit char={} id={} base={} system={}",
		    ToWCharSafe(Players.GetActiveCharacterName(client)),
		    client,
		    Hk::Client::GetBaseNickByID(baseId).value(),
		    Hk::Client::GetPlayerSystem(client).value()));
	}
	CATCH_HOOK({})
}

void TerminateTrade__InnerAfter(ClientId client, int accepted)
{
	TRY_HOOK
	{
		if (accepted)
		{ // save both chars to prevent cheating in case of server crash
			Hk::Player::SaveChar(client);
			if (ClientInfo[client].iTradePartner)
				Hk::Player::SaveChar(ClientInfo[client].iTradePartner);
		}

		if (ClientInfo[client].iTradePartner)
			ClientInfo[ClientInfo[client].iTradePartner].iTradePartner = 0;
		ClientInfo[client].iTradePartner = 0;
	}
	CATCH_HOOK({})
}

void InitiateTrade__Inner(ClientId client1, ClientId client2)
{
	if (client1 <= MaxClientId && client2 <= MaxClientId)
	{
		ClientInfo[client1].iTradePartner = client2;
		ClientInfo[client2].iTradePartner = client1;
	}
}

void ActivateEquip__Inner(ClientId client, const XActivateEquip& aq)
{
	TRY_HOOK
	{
		int _;
		const auto lstCargo = Hk::Player::EnumCargo(client, _);

		for (auto& cargo : lstCargo.value())
		{
			if (cargo.iId == aq.sId)
			{
				Archetype::Equipment* eq = Archetype::GetEquipment(cargo.iArchId);
				EquipmentType eqType = Hk::Client::GetEqType(eq);

				if (eqType == ET_ENGINE)
				{
					ClientInfo[client].bEngineKilled = !aq.bActivate;
					if (!aq.bActivate)
						ClientInfo[client].bCruiseActivated = false; // enginekill enabled
				}
			}
		}
	}
	CATCH_HOOK({})
}

void ActivateCruise__Inner(ClientId client, const XActivateCruise& ac)
{
	TRY_HOOK
	{
		ClientInfo[client].bCruiseActivated = ac.bActivate;
	}
	CATCH_HOOK({})
}

void ActivateThrusters__Inner(ClientId client, const XActivateThrusters& at)
{
	TRY_HOOK
	{
		ClientInfo[client].bThrusterActivated = at.bActivate;
	}
	CATCH_HOOK({})
}

bool GFGoodSell__Inner(const SGFGoodSellInfo& gsi, ClientId client)
{
	TRY_HOOK
	{
		// anti-cheat check

		int _;
		const auto lstCargo = Hk::Player::EnumCargo(client, _);
		bool legalSell = false;
		for (const auto& cargo : lstCargo.value())
		{
			if (cargo.iArchId == gsi.iArchId)
			{
				legalSell = true;
				if (abs(gsi.iCount) > cargo.iCount)
				{
					const auto* charName = ToWChar(Players.GetActiveCharacterName(client));
					AddCheaterLog(charName, std::format("Sold more good than possible item={} count={}", gsi.iArchId, gsi.iCount));

					Hk::Message::MsgU(std::format(L"Possible cheating detected ({})", charName));
					Hk::Player::Ban(client, true);
					Hk::Player::Kick(client);
					return false;
				}
				break;
			}
		}
		if (!legalSell)
		{
			const auto* charName = ToWChar(Players.GetActiveCharacterName(client));
			AddCheaterLog(charName, std::format("Sold good player does not have (buggy test), item={}", gsi.iArchId));

			return false;
		}
	}
	CATCH_HOOK({
		AddLog(LogType::Normal,
		    LogLevel::Err,
		    std::format("Exception in {} (client={} ({}))", __FUNCTION__, client, wstos(Hk::Client::GetCharacterNameByID(client).value())));
	})

	return true;
}

bool CharacterInfoReq__Inner(ClientId client, bool)
{
	TRY_HOOK
	{
		if (!ClientInfo[client].bCharSelected)
			ClientInfo[client].bCharSelected = true;
		else
		{ // pushed f1
			uint shipId = 0;
			pub::Player::GetShip(client, shipId);
			if (shipId)
			{ // in space
				ClientInfo[client].tmF1Time = Hk::Time::GetUnixMiliseconds() + FLHookConfig::i()->general.antiF1;
				return false;
			}
		}
	}
	CATCH_HOOK({})

	return true;
}

void CharacterInfoReq__Catch(ClientId client)
{
	AddKickLog(client, "Corrupt charfile?");
	Hk::Player::Kick(client);
}

bool OnConnect__Inner(ClientId client)
{
	TRY_HOOK
	{
		// If Id is too high due to disconnect buffer time then manually drop
		// the connection.
		if (client > MaxClientId)
		{
			AddLog(LogType::Normal, LogLevel::Warn, std::format("INFO: Blocking connect in {} due to invalid id, id={}", __FUNCTION__, client));
			CDPClientProxy* cdpClient = clientProxyArray[client - 1];
			if (!cdpClient)
				return false;
			cdpClient->Disconnect();
			return false;
		}

		// If this client is in the anti-F1 timeout then force the disconnect.
		if (ClientInfo[client].tmF1TimeDisconnect > Hk::Time::GetUnixMiliseconds())
		{
			// manual disconnect
			CDPClientProxy* cdpClient = clientProxyArray[client - 1];
			if (!cdpClient)
				return false;
			cdpClient->Disconnect();
			return false;
		}

		ClientInfo[client].iConnects++;
		ClearClientInfo(client);
	}
	CATCH_HOOK({})

	return true;
}

void OnConnect__InnerAfter(ClientId client)
{
	TRY_HOOK
	{
		// event
		std::wstring ip = Hk::Admin::GetPlayerIP(client);
		ProcessEvent(std::format(L"connect id={} ip={}", client, ip));
	}
	CATCH_HOOK({})
}

void DisConnect__Inner(ClientId client, EFLConnection)
{
	if (client <= MaxClientId && client > 0 && !ClientInfo[client].bDisconnected)
	{
		ClientInfo[client].bDisconnected = true;
		ClientInfo[client].lstMoneyFix.clear();
		ClientInfo[client].iTradePartner = 0;

		const auto* charName = ToWCharSafe(Players.GetActiveCharacterName(client));
		ProcessEvent(std::format(L"disconnect char={} id={}", charName, client));
	}
}

void JumpInComplete__InnerAfter(uint systemId, uint shipId)
{
	TRY_HOOK
	{
		const auto client = Hk::Client::GetClientIdByShip(shipId);
		if (client.has_error())
			return;

		// event
		ProcessEvent(std::format(L"jumpin char={} id={} system={}",
		    ToWCharSafe(Players.GetActiveCharacterName(client.value())),
		    client.value(),
		    Hk::Client::GetSystemNickByID(systemId).value()));
	}
	CATCH_HOOK({})
}

void SystemSwitchOutComplete__InnerAfter(uint, ClientId client)
{
	TRY_HOOK
	{
		const auto system = Hk::Client::GetPlayerSystem(client);
		ProcessEvent(std::format(L"switchout char={} id={} system={}", ToWCharSafe(Players.GetActiveCharacterName(client)), client, system.value()));
	}
	CATCH_HOOK({})
}

bool Login__InnerBefore(const SLoginInfo& li, ClientId client)
{
	// The startup cache disables reading of the banned file. Check this manually on
	// login and boot the player if they are banned.

	CAccount* acc = Players.FindAccountFromClientID(client);
	if (acc)
	{
		std::wstring dir = Hk::Client::GetAccountDirName(acc);

		char szDataPath[MAX_PATH];
		GetUserDataPath(szDataPath);

		std::string path = std::string(szDataPath) + "\\Accts\\MultiPlayer\\" + wstos(dir) + "\\banned";

		FILE* file = fopen(path.c_str(), "r");
		if (file)
		{
			fclose(file);

			// Ban the player
			st6::wstring flStr((ushort*)acc->wszAccId);
			Players.BanAccount(flStr, true);

			// Kick them
			acc->ForceLogout();

			return false;
		}
	}

	return true;
}

bool Login__InnerAfter(const SLoginInfo& li, ClientId client)
{
	TRY_HOOK
	{
		if (client > MaxClientId)
			return false; // DisconnectDelay bug

		if (!Hk::Client::IsValidClientID(client))
			return false; // player was kicked

		// Kick the player if the account Id doesn't exist. This is caused
		// by a duplicate log on.
		CAccount* acc = Players.FindAccountFromClientID(client);
		if (acc && !acc->wszAccId)
		{
			acc->ForceLogout();
			return false;
		}

		// check for ip ban
		auto ip = Hk::Admin::GetPlayerIP(client);

		for (const auto& ban : FLHookConfig::i()->bans.banWildcardsAndIPs)
		{
			if (Wildcard::Fit(wstos(ban).c_str(), wstos(ip).c_str()))
			{
				AddKickLog(client, wstos(std::format(L"IP/Hostname ban({} matches {})", ip.c_str(), ban.c_str())));
				if (FLHookConfig::i()->bans.banAccountOnMatch)
					Hk::Player::Ban(client, true);
				Hk::Player::Kick(client);
			}
		}

		// resolve
		RESOLVE_IP rip = {client, ClientInfo[client].iConnects, ip};

		EnterCriticalSection(&csIPResolve);
		g_lstResolveIPs.push_back(rip);
		LeaveCriticalSection(&csIPResolve);

		// count players
		PlayerData* playerData = nullptr;
		uint playerCount = 0;
		while ((playerData = Players.traverse_active(playerData)))
			playerCount++;

		if (playerCount > (Players.GetMaxPlayerCount() - FLHookConfig::i()->general.reservedSlots))
		{ // check if player has a reserved slot
			std::wstring dir = Hk::Client::GetAccountDirName(acc);
			std::string userFile = CoreGlobals::c()->accPath + wstos(dir) + "\\flhookuser.ini";

			bool reserved = IniGetB(userFile, "Settings", "ReservedSlot", false);
			if (!reserved)
			{
				Hk::Player::Kick(client);
				return false;
			}
		}

		LoadUserSettings(client);

		AddConnectLog(client, wstos(ip));
	}
	CATCH_HOOK({
		CAccount* acc = Players.FindAccountFromClientID(client);
		if (acc)
			acc->ForceLogout();
		return false;
	})

	return true;
}

void GoTradelane__Inner(ClientId client, const XGoTradelane& gtl)
{
	if (client <= MaxClientId && client > 0)
		ClientInfo[client].bTradelane = true;
}

void GoTradelane__Catch(ClientId client, const XGoTradelane& gtl)
{
	uint system;
	pub::Player::GetSystem(client, system);
	AddLog(LogType::Normal,
	    LogLevel::Err,
	    wstos(std::format(L"Exception in IServerImpl::GoTradelane charname={} sys=0x{:08X} arch=0x{:08X} arch2=0x{:08X}",
	        Hk::Client::GetCharacterNameByID(client).value(),
	        system,
	        gtl.iTradelaneSpaceObj1,
	        gtl.iTradelaneSpaceObj2)));
}

void StopTradelane__Inner(ClientId client, uint, uint, uint)
{
	if (client <= MaxClientId && client > 0)
		ClientInfo[client].bTradelane = false;
}

void Shutdown__InnerAfter()
{
	FLHookShutdown();
}

// The maximum number of players we can support is MaxClientId
// Add one to the maximum number to allow renames
const int g_MaxPlayers = MaxClientId + 1;

void Startup__Inner(const SStartupInfo& si)
{
	FLHookInit_Pre();

	// Startup the server with this number of players.
	char* address = (reinterpret_cast<char*>(hModServer) + ADDR_SRV_PLAYERDBMAXPLAYERSPATCH);
	char nop[] = {'\x90'};
	char movECX[] = {'\xB9'};
	WriteProcMem(address, movECX, sizeof(movECX));
	WriteProcMem(address + 1, &g_MaxPlayers, sizeof(g_MaxPlayers));
	WriteProcMem(address + 5, nop, sizeof(nop));

	StartupCache::Init();
}

void Startup__InnerAfter(const SStartupInfo& si)
{
	// Patch to set maximum number of players to connect. This is normally
	// less than MaxClientId
	char* address = (reinterpret_cast<char*>(hModServer) + ADDR_SRV_PLAYERDBMAXPLAYERS);
	WriteProcMem(address, reinterpret_cast<const void*>(&si.iMaxPlayers), sizeof(g_MaxPlayers));

	// read base market data from ini
	LoadBaseMarket();

	// Clean up any mail to chars that no longer exist
	MailManager::i()->CleanUpOldMail();

	StartupCache::Done();

	Console::ConInfo("FLHook Ready");

	CoreGlobals::i()->flhookReady = true;
}
}

/* The functions that the game calls instead of its own ones.
 *
 * Most of them write the call to the debug log, call the plugins, the function of the game, and then the plugins again. Those take one line below. The others
 * are written out, because FLHook itself has something to do in them. */

// The value of an argument for the debug log. Structs and lists are not written out.
template<typename T>
std::string ToLogText(const T& value)
{
	if constexpr (std::is_same_v<T, bool> || std::is_floating_point_v<T>)
		return std::format("{}", value);
	else if constexpr (std::is_integral_v<T> || std::is_enum_v<T>)
		return std::to_string(static_cast<int64_t>(value));
	else if constexpr (std::is_convertible_v<T, const char*>)
		return value ? value : "";
	else if constexpr (std::is_convertible_v<T, const wchar_t*>)
		return value ? wstos(value) : "";
	else if constexpr (std::is_pointer_v<T>)
		return std::format("{}", static_cast<const void*>(value));
	else
		return "...";
}

// Use LOG_CALL(client, shipId) to log "FunctionName(client = 1, shipId = 2)".
template<typename... Args>
void LogCall(const char* function, const char* names, const Args&... args)
{
	if (!IsDebugLogUsed())
		return;

	std::istringstream nameStream(names);
	std::string text;
	for (const auto& value : {ToLogText(args)...})
	{
		std::string name;
		std::getline(nameStream >> std::ws, name, ',');
		text += std::format("{}{} = {}", text.empty() ? "" : ", ", name, value);
	}
	AddLog(LogType::Normal, LogLevel::Debug, std::format("{}({})", function, text));
}

#define LOG_CALL(...) LogCall(__FUNCTION__, #__VA_ARGS__, __VA_ARGS__)

// Calls a function of the client interface. FLHook has replaced the table of functions of that object, so the original table is put back during the call.
template<typename F>
auto CallClient(const F& call)
{
	struct OriginalTable
	{
		char* hookedTable;

		OriginalTable()
		{
			memcpy(&hookedTable, &Client, sizeof(hookedTable));
			memcpy(&Client, &OldClient, sizeof(OldClient));
		}
		~OriginalTable() { memcpy(&Client, &hookedTable, sizeof(hookedTable)); }
	} originalTable;

	return call();
}

#define CLIENT_FUNCTION(name, parameters, ...)                                                       \
	bool IClientImpl::name parameters                                                                \
	{                                                                                                \
		LOG_CALL(__VA_ARGS__);                                                                       \
		auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__##name, __VA_ARGS__); \
		if (!skip)                                                                                   \
			retVal = CallClient([&] { return name(__VA_ARGS__); });                                  \
		CallPluginsAfter(HookedCall::IClientImpl__##name, __VA_ARGS__);                              \
		return retVal;                                                                               \
	}

#define CLIENT_FUNCTION_WITHOUT_HOOK(returnType, name, parameters, ...) \
	returnType IClientImpl::name parameters                             \
	{                                                                   \
		LOG_CALL(__VA_ARGS__);                                          \
		return CallClient([&] { return name(__VA_ARGS__); });           \
	}

CLIENT_FUNCTION(Send_FLPACKET_COMMON_FIREWEAPON, (ClientId client, XFireWeaponInfo& fwi), client, fwi)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATEEQUIP, (ClientId client, XActivateEquip& aq), client, aq)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATECRUISE, (ClientId client, XActivateCruise& aq), client, aq)
CLIENT_FUNCTION(Send_FLPACKET_COMMON_ACTIVATETHRUSTERS, (ClientId client, XActivateThrusters& aq), client, aq)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SETTARGET, (ClientId client, XSetTarget& st), client, st)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_6, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_GOTRADELANE, (ClientId client, XGoTradelane& tl), client, tl)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_STOPTRADELANE, (ClientId client, uint shipId, uint archTradelane1, uint archTradelane2), client, shipId,
    archTradelane1, archTradelane2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_JETTISONCARGO, (ClientId client, XJettisonCargo& jc), client, jc)

bool IClientImpl::SendPacket(ClientId client, void* _genArg1)
{
	return CallClient([&] { return SendPacket(client, _genArg1); });
}

bool IClientImpl::Startup(uint _genArg1, uint _genArg2)
{
	IClientImpl__Startup__Inner(_genArg1, _genArg2);
	return CallClient([&] { return Startup(_genArg1, _genArg2); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(void, nullsub, (uint _genArg1), _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_LOGINRESPONSE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_CHARACTERINFO, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_CHARSELECTVERIFIED, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)

void IClientImpl::Shutdown()
{
	CallClient([&] { Shutdown(); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(bool, CDPClientProxy__Disconnect, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(uint, CDPClientProxy__GetSendQSize, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(uint, CDPClientProxy__GetSendQBytes, (ClientId client), client)

double IClientImpl::CDPClientProxy__GetLinkSaturation(ClientId client)
{
	auto [retVal, skip] = CallPluginsBefore<double>(HookedCall::IClientImpl__CDPClientProxy__GetLinkSaturation, client);
	if (!skip)
		retVal = CallClient([&] { return CDPClientProxy__GetLinkSaturation(client); });
	CallPluginsAfter(HookedCall::IClientImpl__CDPClientProxy__GetLinkSaturation, client);
	return retVal;
}

CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETSHIPARCH, (ClientId client, uint shipArch), client, shipArch)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETHULLSTATUS, (ClientId client, float status), client, status)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETCOLLISIONGROUPS, (ClientId client, st6::list<XCollision>& collisionGroupList), client, collisionGroupList)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETEQUIPMENT, (ClientId client, st6::vector<EquipDesc>& equipmentVector), client, equipmentVector)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_26, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETADDITEM, (ClientId client, FLPACKET_UNKNOWN& _genArg1, FLPACKET_UNKNOWN& _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_28, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETSTARTROOM, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYCHARACTER, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATECHAR, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETECHARLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFSCRIPTBEHAVIOR, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYSCRIPTBEHAVIOR, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETESCRIPTBEHAVIORLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_36, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_37, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETEAMBIENTSCRIPTLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFDESTROYMISSIONCOMPUTER, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATEMISSIONCOMPUTER, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETEMISSIONCOMPUTERLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFMISSIONVENDORACCEPTANCE, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFMISSIONVENDORWHYEMPTY, (ClientId client, uint reason), client, reason)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_44, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFUPDATENEWSBROADCAST, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_GFCOMPLETENEWSBROADCASTLIST, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATESOLAR, (ClientId client, FLPACKET_CREATESOLAR& solar), client, solar)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATESHIP, (ClientId client, FLPACKET_CREATESHIP& ship), client, ship)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATELOOT, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATEMINE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATEGUIDED, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_CREATECOUNTER, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_53, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_54, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)

bool IClientImpl::Send_FLPACKET_COMMON_UPDATEOBJECT(ClientId client, SSPObjUpdateInfo& update)
{
	auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IClientImpl__Send_FLPACKET_COMMON_UPDATEOBJECT, client, update);
	if (!skip)
		retVal = CallClient([&] { return Send_FLPACKET_COMMON_UPDATEOBJECT(client, update); });
	CallPluginsAfter(HookedCall::IClientImpl__Send_FLPACKET_COMMON_UPDATEOBJECT, client, update);
	return retVal;
}

CLIENT_FUNCTION(Send_FLPACKET_SERVER_DESTROYOBJECT, (ClientId client, FLPACKET_DESTROYOBJECT& destroy), client, destroy)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_ACTIVATEOBJECT, (ClientId client, XActivateEquip& aq), client, aq)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_SYSTEM_SWITCH_OUT, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_SYSTEM_SWITCH_IN, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_LAND, (ClientId client, FLPACKET_LAND& land), client, land)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_LAUNCH, (ClientId client, FLPACKET_LAUNCH& launch), client, launch)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_REQUESTCREATESHIPRESP, (ClientId client, bool response, uint shipId), client, response, shipId)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_63, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)

bool IClientImpl::Send_FLPACKET_SERVER_DAMAGEOBJECT(ClientId client, uint objId, DamageList& dmgList)
{
	return CallClient([&] { return Send_FLPACKET_SERVER_DAMAGEOBJECT(client, objId, dmgList); });
}

CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_ITEMTRACTORED, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_USE_ITEM, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETREPUTATION, (ClientId client, FLPACKET_SETREPUTATION& rep), client, rep)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_68, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SENDCOMM,
    (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3, uint _genArg4, uint _genArg5, uint _genArg6, uint _genArg7, uint _genArg8, uint _genArg9,
        uint _genArg10, uint _genArg11, uint _genArg12, uint _genArg13, uint _genArg14, uint _genArg15, uint _genArg16, uint _genArg17, uint _genArg18,
        uint _genArg19, uint _genArg20, uint _genArg21, uint _genArg22),
    client, _genArg1, _genArg2, _genArg3, _genArg4, _genArg5, _genArg6, _genArg7, _genArg8, _genArg9, _genArg10, _genArg11, _genArg12, _genArg13, _genArg14,
    _genArg15, _genArg16, _genArg17, _genArg18, _genArg19, _genArg20, _genArg21, _genArg22)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_70, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SET_MISSION_MESSAGE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_72, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETMISSIONOBJECTIVES, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_74, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_75, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_MARKOBJ, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_77, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SETCASH, (ClientId client, uint cash), client, cash)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_79, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_80, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_81, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_82, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_83, (ClientId client, char* _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_SERVER_REQUEST_RETURNED, (ClientId client, uint shipId, uint flag, uint _genArg1, uint _genArg2), client,
    shipId, flag, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_85, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_86, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)
CLIENT_FUNCTION_WITHOUT_HOOK(
    bool, Send_FLPACKET_SERVER_OBJECTCARGOUPDATE, (SObjectCargoUpdate & cargoUpdate, uint iDunno1, uint iDunno2), cargoUpdate, iDunno1, iDunno2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_BURNFUSE, (ClientId client, FLPACKET_BURNFUSE& burnFuse), client, burnFuse)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_89, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_90, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_91, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_WEAPON_GROUP, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_VISITED_STATE, (ClientId client, uint objHash, int state), client, objHash, state)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_BEST_PATH, (ClientId client, uint objHash, int _genArg2), client, objHash, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_PLAYER_STATS, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_96, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3), client, _genArg1, _genArg2, _genArg3)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_REQUEST_GROUP_POSITIONS, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_MISSION_LOG, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_SET_INTERFACE_STATE, (ClientId client, uint _genArg1, int _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_100, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_101, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_102, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_103, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_104, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_105, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_106, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_107, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(bool, Send_FLPACKET_COMMON_PLAYER_TRADE, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_109, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_SCANNOTIFY, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(
    Send_FLPACKET_SERVER_PLAYERLIST, (ClientId client, wchar_t* characterName, uint _genArg2, char _genArg3), client, characterName, _genArg2, _genArg3)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_112, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_PLAYERLIST_2, (ClientId client), client)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_6, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_7, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE, (ClientId client, FLPACKET_UNKNOWN& _genArg1), client, _genArg1)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_2, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_3, (ClientId client, uint targetId, uint rank), client, targetId, rank)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_4, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION(Send_FLPACKET_SERVER_MISCOBJUPDATE_5, (ClientId client, uint _genArg1, uint _genArg2), client, _genArg1, _genArg2)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_121, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(
    bool, Send_FLPACKET_SERVER_FORMATION_UPDATE, (ClientId client, uint shipId, Vector& formationOffset), client, shipId, formationOffset)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_123, (ClientId client, uint _genArg1, uint _genArg2, uint _genArg3, uint _genArg4, uint _genArg5, uint _genArg6),
    client, _genArg1, _genArg2, _genArg3, _genArg4, _genArg5, _genArg6)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_124, (ClientId client), client)
CLIENT_FUNCTION_WITHOUT_HOOK(void, unknown_125, (ClientId client, uint _genArg1), client, _genArg1)
CLIENT_FUNCTION_WITHOUT_HOOK(int, unknown_126, (char* _genArg1), _genArg1)

// Calls a function of the server, and logs if it takes long. An exception is logged as well, and then the first argument is executed.
#define CALL_SERVER_OR(onException, ...)                                                                         \
	{                                                                                                            \
		static CTimer timer(__FUNCTION__, 100);                                                                  \
		timer.start();                                                                                           \
		TRY_HOOK                                                                                                 \
		{                                                                                                        \
			__VA_ARGS__;                                                                                         \
		}                                                                                                        \
		CATCH_HOOK({                                                                                             \
			AddLog(LogType::Normal, LogLevel::Err, std::format("Exception in {} on server call", __FUNCTION__)); \
			onException;                                                                                         \
		})                                                                                                       \
		timer.stop();                                                                                            \
	}

#define CALL_SERVER(...) CALL_SERVER_OR((void)0, __VA_ARGS__)

#define CHECK_FOR_DISCONNECT                                                                                                   \
	if (ClientInfo[client].bDisconnected)                                                                                      \
	{                                                                                                                          \
		AddLog(LogType::Normal, LogLevel::Err, std::format("Ignoring disconnected client in {} id={}", __FUNCTION__, client)); \
		return;                                                                                                                \
	}

// For functions whose arguments have other types than those of the server
#define SERVER_FUNCTION_AS(name, parameters, serverCall, ...)                       \
	void __stdcall name parameters                                                  \
	{                                                                               \
		LOG_CALL(__VA_ARGS__);                                                      \
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__##name, __VA_ARGS__)) \
			CALL_SERVER(serverCall);                                                \
		CallPluginsAfter(HookedCall::IServerImpl__##name, __VA_ARGS__);             \
	}

#define SERVER_FUNCTION(name, parameters, ...) SERVER_FUNCTION_AS(name, parameters, Server.name(__VA_ARGS__), __VA_ARGS__)

namespace IServerImplHook
{
	void __stdcall FireWeapon(ClientId client, XFireWeaponInfo const& fwi)
	{
		LOG_CALL(client, fwi);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__FireWeapon, client, fwi);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.FireWeapon(client, fwi));
		CallPluginsAfter(HookedCall::IServerImpl__FireWeapon, client, fwi);
	}

	void __stdcall ActivateEquip(ClientId client, XActivateEquip const& aq)
	{
		LOG_CALL(client, aq);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateEquip, client, aq);
		CHECK_FOR_DISCONNECT;
		ActivateEquip__Inner(client, aq);
		if (!skip)
			CALL_SERVER(Server.ActivateEquip(client, aq));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateEquip, client, aq);
	}

	void __stdcall ActivateCruise(ClientId client, XActivateCruise const& ac)
	{
		LOG_CALL(client, ac);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateCruise, client, ac);
		CHECK_FOR_DISCONNECT;
		ActivateCruise__Inner(client, ac);
		if (!skip)
			CALL_SERVER(Server.ActivateCruise(client, ac));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateCruise, client, ac);
	}

	void __stdcall ActivateThrusters(ClientId client, XActivateThrusters const& at)
	{
		LOG_CALL(client, at);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__ActivateThrusters, client, at);
		CHECK_FOR_DISCONNECT;
		ActivateThrusters__Inner(client, at);
		if (!skip)
			CALL_SERVER(Server.ActivateThrusters(client, at));
		CallPluginsAfter(HookedCall::IServerImpl__ActivateThrusters, client, at);
	}

	SERVER_FUNCTION(SetTarget, (ClientId client, XSetTarget const& st), client, st)
	SERVER_FUNCTION(TractorObjects, (ClientId client, XTractorObjects const& to), client, to)

	void __stdcall GoTradelane(ClientId client, XGoTradelane const& gt)
	{
		LOG_CALL(client, gt);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__GoTradelane, client, gt);
		GoTradelane__Inner(client, gt);
		if (!skip)
			CALL_SERVER_OR(GoTradelane__Catch(client, gt), Server.GoTradelane(client, gt));
		CallPluginsAfter(HookedCall::IServerImpl__GoTradelane, client, gt);
	}

	void __stdcall StopTradelane(ClientId client, uint shipId, uint tradelaneRing1, uint tradelaneRing2)
	{
		LOG_CALL(client, shipId, tradelaneRing1, tradelaneRing2);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__StopTradelane, client, shipId, tradelaneRing1, tradelaneRing2);
		StopTradelane__Inner(client, shipId, tradelaneRing1, tradelaneRing2);
		if (!skip)
			CALL_SERVER(Server.StopTradelane(client, shipId, tradelaneRing1, tradelaneRing2));
		CallPluginsAfter(HookedCall::IServerImpl__StopTradelane, client, shipId, tradelaneRing1, tradelaneRing2);
	}

	SERVER_FUNCTION(JettisonCargo, (ClientId client, XJettisonCargo const& jc), client, jc)

	bool __stdcall Startup(SStartupInfo const& si)
	{
		Startup__Inner(si);
		auto [retVal, skip] = CallPluginsBefore<bool>(HookedCall::IServerImpl__Startup, si);
		if (!skip)
			CALL_SERVER(retVal = Server.Startup(si));
		Startup__InnerAfter(si);
		CallPluginsAfter(HookedCall::IServerImpl__Startup, si);
		return retVal;
	}

	void __stdcall Shutdown()
	{
		AddLog(LogType::Normal, LogLevel::Debug, "Shutdown()");
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__Shutdown))
			CALL_SERVER(Server.Shutdown());
		Shutdown__InnerAfter();
	}

	int __stdcall Update()
	{
		auto [retVal, skip] = CallPluginsBefore<int>(HookedCall::IServerImpl__Update);
		Update__Inner();
		if (!skip)
			CALL_SERVER(retVal = Server.Update());
		CallPluginsAfter(HookedCall::IServerImpl__Update);
		return retVal;
	}

	void __stdcall DisConnect(ClientId client, EFLConnection conn)
	{
		LOG_CALL(client, conn);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__DisConnect, client, conn);
		DisConnect__Inner(client, conn);
		if (!skip)
			CALL_SERVER(Server.DisConnect(client, conn));
		CallPluginsAfter(HookedCall::IServerImpl__DisConnect, client, conn);
	}

	void __stdcall OnConnect(ClientId client)
	{
		LOG_CALL(client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__OnConnect, client);
		if (!OnConnect__Inner(client))
			return;
		if (!skip)
			CALL_SERVER(Server.OnConnect(client));
		OnConnect__InnerAfter(client);
		CallPluginsAfter(HookedCall::IServerImpl__OnConnect, client);
	}

	void __stdcall Login(SLoginInfo const& li, ClientId client)
	{
		LOG_CALL(li, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__Login, li, client) && Login__InnerBefore(li, client))
			CALL_SERVER(Server.Login(li, client));
		Login__InnerAfter(li, client);
		if (TempBanManager::i()->CheckIfTempBanned(client))
		{
			Hk::Player::Kick(client);
			return;
		}
		CallPluginsAfter(HookedCall::IServerImpl__Login, li, client);
	}

	void __stdcall CharacterInfoReq(ClientId client, bool _genArg1)
	{
		LOG_CALL(client, _genArg1);
		bool failed = false;
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__CharacterInfoReq, client, _genArg1);
		CHECK_FOR_DISCONNECT;
		if (!CharacterInfoReq__Inner(client, _genArg1))
			return;
		if (!skip)
			CALL_SERVER_OR(failed = true, Server.CharacterInfoReq(client, _genArg1));
		if (failed)
		{
			CharacterInfoReq__Catch(client);
			return;
		}
		CallPluginsAfter(HookedCall::IServerImpl__CharacterInfoReq, client, _genArg1);
	}

	void __stdcall CharacterSelect(CHARACTER_ID const& cid, ClientId client)
	{
		LOG_CALL(cid, client);
		std::string charName = cid.szCharFilename;
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__CharacterSelect, charName, client);
		CHECK_FOR_DISCONNECT;
		if (!CharacterSelect__Inner(cid, client))
			return;
		if (!skip)
			CALL_SERVER(Server.CharacterSelect(cid, client));
		CharacterSelect__InnerAfter(cid, client);
		CallPluginsAfter(HookedCall::IServerImpl__CharacterSelect, charName, client);
	}

	SERVER_FUNCTION(CreateNewCharacter, (SCreateCharacterInfo const& _genArg1, ClientId client), _genArg1, client)
	SERVER_FUNCTION(DestroyCharacter, (CHARACTER_ID const& _genArg1, ClientId client), _genArg1, client)
	SERVER_FUNCTION(ReqShipArch, (uint archId, ClientId client), archId, client)
	SERVER_FUNCTION(ReqHullStatus, (float status, ClientId client), status, client)
	SERVER_FUNCTION(ReqCollisionGroups, (st6::list<CollisionGroupDesc> const& collisionGroups, ClientId client), collisionGroups, client)
	SERVER_FUNCTION(ReqEquipment, (EquipDescList const& edl, ClientId client), edl, client)
	SERVER_FUNCTION(ReqAddItem, (uint goodId, char const* hardpoint, int count, float status, bool mounted, ClientId client), goodId, hardpoint, count, status,
	    mounted, client)
	SERVER_FUNCTION(ReqRemoveItem, (ushort slotId, int count, ClientId client), slotId, count, client)
	SERVER_FUNCTION(ReqModifyItem, (ushort slotId, char const* hardpoint, int count, float status, bool mounted, ClientId client), slotId, hardpoint, count,
	    status, mounted, client)
	SERVER_FUNCTION(ReqSetCash, (int cash, ClientId client), cash, client)
	SERVER_FUNCTION(ReqChangeCash, (int cashAdd, ClientId client), cashAdd, client)

	void __stdcall BaseEnter(uint baseId, ClientId client)
	{
		LOG_CALL(baseId, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__BaseEnter, baseId, client);
		CHECK_FOR_DISCONNECT;
		BaseEnter__Inner(baseId, client);
		if (!skip)
			CALL_SERVER(Server.BaseEnter(baseId, client));
		BaseEnter__InnerAfter(baseId, client);
		CallPluginsAfter(HookedCall::IServerImpl__BaseEnter, baseId, client);
	}

	void __stdcall BaseExit(uint baseId, ClientId client)
	{
		LOG_CALL(baseId, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__BaseExit, baseId, client);
		CHECK_FOR_DISCONNECT;
		BaseExit__Inner(baseId, client);
		if (!skip)
			CALL_SERVER(Server.BaseExit(baseId, client));
		BaseExit__InnerAfter(baseId, client);
		CallPluginsAfter(HookedCall::IServerImpl__BaseExit, baseId, client);
	}

	SERVER_FUNCTION(LocationEnter, (uint locationId, ClientId client), locationId, client)
	SERVER_FUNCTION(LocationExit, (uint locationId, ClientId client), locationId, client)
	SERVER_FUNCTION(BaseInfoRequest, (unsigned int _genArg1, unsigned int _genArg2, bool _genArg3), _genArg1, _genArg2, _genArg3)
	SERVER_FUNCTION(LocationInfoRequest, (unsigned int _genArg1, unsigned int _genArg2, bool _genArg3), _genArg1, _genArg2, _genArg3)
	SERVER_FUNCTION(GFObjSelect, (unsigned int _genArg1, unsigned int _genArg2), _genArg1, _genArg2)
	SERVER_FUNCTION(GFGoodVaporized, (SGFGoodVaporizedInfo const& gvi, ClientId client), gvi, client)
	SERVER_FUNCTION(MissionResponse, (unsigned int _genArg1, unsigned long _genArg2, bool _genArg3, ClientId client), _genArg1, _genArg2, _genArg3, client)
	SERVER_FUNCTION(TradeResponse, (unsigned char const* _genArg1, int _genArg2, ClientId client), _genArg1, _genArg2, client)
	SERVER_FUNCTION(GFGoodBuy, (SGFGoodBuyInfo const& _genArg1, ClientId client), _genArg1, client)

	void __stdcall GFGoodSell(SGFGoodSellInfo const& _genArg1, ClientId client)
	{
		LOG_CALL(_genArg1, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__GFGoodSell, _genArg1, client);
		CHECK_FOR_DISCONNECT;
		if (!GFGoodSell__Inner(_genArg1, client))
			return;
		if (!skip)
			CALL_SERVER(Server.GFGoodSell(_genArg1, client));
		CallPluginsAfter(HookedCall::IServerImpl__GFGoodSell, _genArg1, client);
	}

	void __stdcall SystemSwitchOutComplete(uint shipId, ClientId client)
	{
		LOG_CALL(shipId, client);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__SystemSwitchOutComplete, shipId, client))
			CALL_SERVER(Server.SystemSwitchOutComplete(shipId, client));
		SystemSwitchOutComplete__InnerAfter(shipId, client);
		CallPluginsAfter(HookedCall::IServerImpl__SystemSwitchOutComplete, shipId, client);
	}

	void __stdcall PlayerLaunch(uint shipId, ClientId client)
	{
		LOG_CALL(shipId, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__PlayerLaunch, shipId, client);
		CHECK_FOR_DISCONNECT;
		PlayerLaunch__Inner(shipId, client);
		if (!skip)
			CALL_SERVER(Server.PlayerLaunch(shipId, client));
		PlayerLaunch__InnerAfter(shipId, client);
		CallPluginsAfter(HookedCall::IServerImpl__PlayerLaunch, shipId, client);
	}

	void __stdcall LaunchComplete(uint baseId, uint shipId)
	{
		LOG_CALL(baseId, shipId);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__LaunchComplete, baseId, shipId);
		LaunchComplete__Inner(baseId, shipId);
		if (!skip)
			CALL_SERVER(Server.LaunchComplete(baseId, shipId));
		CallPluginsAfter(HookedCall::IServerImpl__LaunchComplete, baseId, shipId);
	}

	void __stdcall JumpInComplete(uint systemId, uint shipId)
	{
		LOG_CALL(systemId, shipId);
		if (!CallPluginsBefore<void>(HookedCall::IServerImpl__JumpInComplete, systemId, shipId))
			CALL_SERVER(Server.JumpInComplete(systemId, shipId));
		JumpInComplete__InnerAfter(systemId, shipId);
		CallPluginsAfter(HookedCall::IServerImpl__JumpInComplete, systemId, shipId);
	}

	SERVER_FUNCTION(Hail, (unsigned int _genArg1, unsigned int _genArg2, unsigned int _genArg3), _genArg1, _genArg2, _genArg3)

	void __stdcall SPObjUpdate(SSPObjUpdateInfo const& ui, ClientId client)
	{
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPObjUpdate, ui, client);
		CHECK_FOR_DISCONNECT;
		if (!SPObjUpdate__Inner(ui, client))
			return;
		if (!skip)
			CALL_SERVER(Server.SPObjUpdate(ui, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPObjUpdate, ui, client);
	}

	void __stdcall SPMunitionCollision(SSPMunitionCollisionInfo const& mci, ClientId client)
	{
		LOG_CALL(mci, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPMunitionCollision, mci, client);
		CHECK_FOR_DISCONNECT;
		SPMunitionCollision__Inner(mci, client);
		if (!skip)
			CALL_SERVER(Server.SPMunitionCollision(mci, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPMunitionCollision, mci, client);
	}

	void __stdcall SPObjCollision(SSPObjCollisionInfo const& oci, ClientId client)
	{
		LOG_CALL(oci, client);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__SPObjCollision, oci, client);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.SPObjCollision(oci, client));
		CallPluginsAfter(HookedCall::IServerImpl__SPObjCollision, oci, client);
	}

	SERVER_FUNCTION(SPRequestUseItem, (SSPUseItem const& ui, ClientId client), ui, client)
	SERVER_FUNCTION(SPRequestInvincibility, (uint shipId, bool enable, InvincibilityReason reason, ClientId client), shipId, enable, reason, client)
	SERVER_FUNCTION(RequestEvent, (int eventType, uint shipId, uint dockTarget, uint _genArg1, ulong _genArg2, ClientId client), eventType, shipId, dockTarget,
	    _genArg1, _genArg2, client)
	SERVER_FUNCTION(RequestCancel, (int eventType, uint shipId, uint _genArg1, ulong _genArg2, ClientId client), eventType, shipId, _genArg1, _genArg2, client)
	SERVER_FUNCTION(
	    MineAsteroid, (uint systemId, Vector const& pos, uint crateId, uint lootId, uint count, ClientId client), systemId, pos, crateId, lootId, count, client)
	SERVER_FUNCTION(RequestCreateShip, (ClientId client), client)
	SERVER_FUNCTION(SPScanCargo, (uint const& _genArg1, uint const& _genArg2, uint _genArg3), _genArg1, _genArg2, _genArg3)
	SERVER_FUNCTION(SetManeuver, (ClientId client, XSetManeuver const& sm), client, sm)
	SERVER_FUNCTION(InterfaceItemUsed, (uint _genArg1, uint _genArg2), _genArg1, _genArg2)
	SERVER_FUNCTION(AbortMission, (ClientId client, uint _genArg1), client, _genArg1)
	SERVER_FUNCTION_AS(
	    SetWeaponGroup, (ClientId client, uint _genArg1, int _genArg2), Server.SetWeaponGroup(client, (uchar*)_genArg1, _genArg2), client, _genArg1, _genArg2)
	SERVER_FUNCTION_AS(
	    SetVisitedState, (ClientId client, uint objHash, int state), Server.SetVisitedState(client, (uchar*)objHash, state), client, objHash, state)
	SERVER_FUNCTION_AS(RequestBestPath, (ClientId client, BestPathInfo* bpi, int bestPathInfoStructSize),
	    Server.RequestBestPath(client, (uchar*)bpi, bestPathInfoStructSize), client, bpi, bestPathInfoStructSize)
	SERVER_FUNCTION_AS(RequestPlayerStats, (ClientId client, uint _genArg1, int _genArg2), Server.RequestPlayerStats(client, (uchar*)_genArg1, _genArg2),
	    client, _genArg1, _genArg2)
	SERVER_FUNCTION_AS(PopupDialog, (ClientId client, uint buttonClicked), Server.PopUpDialog(client, buttonClicked), client, buttonClicked)
	SERVER_FUNCTION_AS(RequestGroupPositions, (ClientId client, uint _genArg1, int _genArg2), Server.RequestGroupPositions(client, (uchar*)_genArg1, _genArg2),
	    client, _genArg1, _genArg2)
	SERVER_FUNCTION_AS(SetInterfaceState, (ClientId client, uint _genArg1, int _genArg2), Server.SetInterfaceState(client, (uchar*)_genArg1, _genArg2), client,
	    _genArg1, _genArg2)
	SERVER_FUNCTION_AS(RequestRankLevel, (ClientId client, uint _genArg1, int _genArg2), Server.RequestRankLevel(client, (uchar*)_genArg1, _genArg2), client,
	    _genArg1, _genArg2)

	void __stdcall InitiateTrade(ClientId client1, ClientId client2)
	{
		LOG_CALL(client1, client2);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__InitiateTrade, client1, client2);
		InitiateTrade__Inner(client1, client2);
		if (!skip)
			CALL_SERVER(Server.InitiateTrade(client1, client2));
		CallPluginsAfter(HookedCall::IServerImpl__InitiateTrade, client1, client2);
	}

	void __stdcall TerminateTrade(ClientId client, int accepted)
	{
		LOG_CALL(client, accepted);
		const bool skip = CallPluginsBefore<void>(HookedCall::IServerImpl__TerminateTrade, client, accepted);
		CHECK_FOR_DISCONNECT;
		if (!skip)
			CALL_SERVER(Server.TerminateTrade(client, accepted));
		TerminateTrade__InnerAfter(client, accepted);
		CallPluginsAfter(HookedCall::IServerImpl__TerminateTrade, client, accepted);
	}

	SERVER_FUNCTION(AcceptTrade, (ClientId client, bool _genArg1), client, _genArg1)
	SERVER_FUNCTION(SetTradeMoney, (ClientId client, ulong _genArg1), client, _genArg1)
	SERVER_FUNCTION(AddTradeEquip, (ClientId client, EquipDesc const& ed), client, ed)
	SERVER_FUNCTION(DelTradeEquip, (ClientId client, EquipDesc const& ed), client, ed)
	SERVER_FUNCTION(RequestTrade, (uint _genArg1, uint _genArg2), _genArg1, _genArg2)
	SERVER_FUNCTION(StopTradeRequest, (ClientId client), client)

	void __stdcall Dock([[maybe_unused]] uint const& _genArg1, [[maybe_unused]] uint const& _genArg2)
	{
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

HookEntry IServerImplEntries[] = {
    {FARPROC(IServerImplHook::SubmitChat), -0x008, nullptr},
    {FARPROC(IServerImplHook::FireWeapon), 0x000, nullptr},
    {FARPROC(IServerImplHook::ActivateEquip), 0x004, nullptr},
    {FARPROC(IServerImplHook::ActivateCruise), 0x008, nullptr},
    {FARPROC(IServerImplHook::ActivateThrusters), 0x00C, nullptr},
    {FARPROC(IServerImplHook::SetTarget), 0x010, nullptr},
    {FARPROC(IServerImplHook::TractorObjects), 0x014, nullptr},
    {FARPROC(IServerImplHook::GoTradelane), 0x018, nullptr},
    {FARPROC(IServerImplHook::StopTradelane), 0x01C, nullptr},
    {FARPROC(IServerImplHook::JettisonCargo), 0x020, nullptr},
    {FARPROC(IServerImplHook::DisConnect), 0x040, nullptr},
    {FARPROC(IServerImplHook::OnConnect), 0x044, nullptr},
    {FARPROC(IServerImplHook::Login), 0x048, nullptr},
    {FARPROC(IServerImplHook::CharacterInfoReq), 0x04C, nullptr},
    {FARPROC(IServerImplHook::CharacterSelect), 0x050, nullptr},
    {FARPROC(IServerImplHook::CreateNewCharacter), 0x058, nullptr},
    {FARPROC(IServerImplHook::DestroyCharacter), 0x05C, nullptr},
    {FARPROC(IServerImplHook::ReqShipArch), 0x064, nullptr},
    {FARPROC(IServerImplHook::ReqHullStatus), 0x068, nullptr},
    {FARPROC(IServerImplHook::ReqCollisionGroups), 0x06C, nullptr},
    {FARPROC(IServerImplHook::ReqEquipment), 0x070, nullptr},
    {FARPROC(IServerImplHook::ReqAddItem), 0x078, nullptr},
    {FARPROC(IServerImplHook::ReqRemoveItem), 0x07C, nullptr},
    {FARPROC(IServerImplHook::ReqModifyItem), 0x080, nullptr},
    {FARPROC(IServerImplHook::ReqSetCash), 0x084, nullptr},
    {FARPROC(IServerImplHook::ReqChangeCash), 0x088, nullptr},
    {FARPROC(IServerImplHook::BaseEnter), 0x08C, nullptr},
    {FARPROC(IServerImplHook::BaseExit), 0x090, nullptr},
    {FARPROC(IServerImplHook::LocationEnter), 0x094, nullptr},
    {FARPROC(IServerImplHook::LocationExit), 0x098, nullptr},
    {FARPROC(IServerImplHook::BaseInfoRequest), 0x09C, nullptr},
    {FARPROC(IServerImplHook::LocationInfoRequest), 0x0A0, nullptr},
    {FARPROC(IServerImplHook::GFObjSelect), 0x0A4, nullptr},
    {FARPROC(IServerImplHook::GFGoodVaporized), 0x0A8, nullptr},
    {FARPROC(IServerImplHook::MissionResponse), 0x0AC, nullptr},
    {FARPROC(IServerImplHook::TradeResponse), 0x0B0, nullptr},
    {FARPROC(IServerImplHook::GFGoodBuy), 0x0B4, nullptr},
    {FARPROC(IServerImplHook::GFGoodSell), 0x0B8, nullptr},
    {FARPROC(IServerImplHook::SystemSwitchOutComplete), 0x0BC, nullptr},
    {FARPROC(IServerImplHook::PlayerLaunch), 0x0C0, nullptr},
    {FARPROC(IServerImplHook::LaunchComplete), 0x0C4, nullptr},
    {FARPROC(IServerImplHook::JumpInComplete), 0x0C8, nullptr},
    {FARPROC(IServerImplHook::Hail), 0x0CC, nullptr},
    {FARPROC(IServerImplHook::SPObjUpdate), 0x0D0, nullptr},
    {FARPROC(IServerImplHook::SPMunitionCollision), 0x0D4, nullptr},
    {FARPROC(IServerImplHook::SPObjCollision), 0x0DC, nullptr},
    {FARPROC(IServerImplHook::SPRequestUseItem), 0x0E0, nullptr},
    {FARPROC(IServerImplHook::SPRequestInvincibility), 0x0E4, nullptr},
    {FARPROC(IServerImplHook::RequestEvent), 0x0F0, nullptr},
    {FARPROC(IServerImplHook::RequestCancel), 0x0F4, nullptr},
    {FARPROC(IServerImplHook::MineAsteroid), 0x0F8, nullptr},
    {FARPROC(IServerImplHook::RequestCreateShip), 0x100, nullptr},
    {FARPROC(IServerImplHook::SPScanCargo), 0x104, nullptr},
    {FARPROC(IServerImplHook::SetManeuver), 0x108, nullptr},
    {FARPROC(IServerImplHook::InterfaceItemUsed), 0x10C, nullptr},
    {FARPROC(IServerImplHook::AbortMission), 0x110, nullptr},
    {FARPROC(IServerImplHook::SetWeaponGroup), 0x118, nullptr},
    {FARPROC(IServerImplHook::SetVisitedState), 0x11C, nullptr},
    {FARPROC(IServerImplHook::RequestBestPath), 0x120, nullptr},
    {FARPROC(IServerImplHook::RequestPlayerStats), 0x124, nullptr},
    {FARPROC(IServerImplHook::PopupDialog), 0x128, nullptr},
    {FARPROC(IServerImplHook::RequestGroupPositions), 0x12C, nullptr},
    {FARPROC(IServerImplHook::SetInterfaceState), 0x134, nullptr},
    {FARPROC(IServerImplHook::RequestRankLevel), 0x138, nullptr},
    {FARPROC(IServerImplHook::InitiateTrade), 0x13C, nullptr},
    {FARPROC(IServerImplHook::TerminateTrade), 0x140, nullptr},
    {FARPROC(IServerImplHook::AcceptTrade), 0x144, nullptr},
    {FARPROC(IServerImplHook::SetTradeMoney), 0x148, nullptr},
    {FARPROC(IServerImplHook::AddTradeEquip), 0x14C, nullptr},
    {FARPROC(IServerImplHook::DelTradeEquip), 0x150, nullptr},
    {FARPROC(IServerImplHook::RequestTrade), 0x154, nullptr},
    {FARPROC(IServerImplHook::StopTradeRequest), 0x158, nullptr},
    {FARPROC(IServerImplHook::Dock), 0x16C, nullptr},
};

void PluginManager::setupProps()
{
	setProps(HookedCall::IEngine__CShip__Init, true, false);
	setProps(HookedCall::IEngine__CShip__Destroy, true, false);
	setProps(HookedCall::IEngine__UpdateTime, true, true);
	setProps(HookedCall::IEngine__ElapseTime, true, true);
	setProps(HookedCall::IEngine__DockCall, true, false);
	setProps(HookedCall::IEngine__LaunchPosition, true, false);
	setProps(HookedCall::IEngine__ShipDestroyed, true, false);
	setProps(HookedCall::IEngine__BaseDestroyed, true, false);
	setProps(HookedCall::IEngine__GuidedHit, true, false);
	setProps(HookedCall::IEngine__AddDamageEntry, true, true);
	setProps(HookedCall::IEngine__DamageHit, true, false);
	setProps(HookedCall::IEngine__AllowPlayerDamage, true, false);
	setProps(HookedCall::IEngine__SendDeathMessage, true, false);
	setProps(HookedCall::FLHook__TimerCheckKick, true, false);
	setProps(HookedCall::FLHook__TimerNPCAndF1Check, true, false);
	setProps(HookedCall::FLHook__UserCommand__Process, true, false);
	setProps(HookedCall::FLHook__AdminCommand__Help, true, true);
	setProps(HookedCall::FLHook__AdminCommand__Process, true, false);
	setProps(HookedCall::FLHook__LoadSettings, true, true);
	setProps(HookedCall::FLHook__LoadCharacterSettings, true, true);
	setProps(HookedCall::FLHook__ClearClientInfo, true, true);
	setProps(HookedCall::FLHook__ProcessEvent, true, false);
	setProps(HookedCall::IChat__SendChat, true, false);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_COMMON_FIREWEAPON, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_COMMON_ACTIVATEEQUIP, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_COMMON_ACTIVATECRUISE, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_COMMON_ACTIVATETHRUSTERS, true, true);
	setProps(HookedCall::IClientImpl__CDPClientProxy__GetLinkSaturation, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETSHIPARCH, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETHULLSTATUS, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETCOLLISIONGROUPS, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETEQUIPMENT, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETADDITEM, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETSTARTROOM, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATESOLAR, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATESHIP, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATELOOT, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATEMINE, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATEGUIDED, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_CREATECOUNTER, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_COMMON_UPDATEOBJECT, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_DESTROYOBJECT, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_ACTIVATEOBJECT, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_LAUNCH, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_REQUESTCREATESHIPRESP, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_USE_ITEM, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETREPUTATION, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SENDCOMM, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SET_MISSION_MESSAGE, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETMISSIONOBJECTIVES, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SETCASH, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_BURNFUSE, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_SCANNOTIFY, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_PLAYERLIST, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_PLAYERLIST_2, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_MISCOBJUPDATE_6, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_MISCOBJUPDATE_7, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_MISCOBJUPDATE, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_MISCOBJUPDATE_2, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_MISCOBJUPDATE_3, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_MISCOBJUPDATE_4, true, true);
	setProps(HookedCall::IClientImpl__Send_FLPACKET_SERVER_MISCOBJUPDATE_5, true, true);
	setProps(HookedCall::IServerImpl__FireWeapon, true, true);
	setProps(HookedCall::IServerImpl__ActivateEquip, true, true);
	setProps(HookedCall::IServerImpl__ActivateCruise, true, true);
	setProps(HookedCall::IServerImpl__ActivateThrusters, true, true);
	setProps(HookedCall::IServerImpl__SetTarget, true, true);
	setProps(HookedCall::IServerImpl__TractorObjects, true, true);
	setProps(HookedCall::IServerImpl__GoTradelane, true, true);
	setProps(HookedCall::IServerImpl__StopTradelane, true, true);
	setProps(HookedCall::IServerImpl__JettisonCargo, true, true);
	setProps(HookedCall::IServerImpl__Startup, true, true);
	setProps(HookedCall::IServerImpl__Shutdown, true, false);
	setProps(HookedCall::IServerImpl__Update, true, true);
	setProps(HookedCall::IServerImpl__DisConnect, true, true);
	setProps(HookedCall::IServerImpl__OnConnect, true, true);
	setProps(HookedCall::IServerImpl__Login, true, true);
	setProps(HookedCall::IServerImpl__CharacterInfoReq, true, true);
	setProps(HookedCall::IServerImpl__CharacterSelect, true, true);
	setProps(HookedCall::IServerImpl__CreateNewCharacter, true, true);
	setProps(HookedCall::IServerImpl__DestroyCharacter, true, true);
	setProps(HookedCall::IServerImpl__ReqShipArch, true, true);
	setProps(HookedCall::IServerImpl__ReqHullStatus, true, true);
	setProps(HookedCall::IServerImpl__ReqCollisionGroups, true, true);
	setProps(HookedCall::IServerImpl__ReqEquipment, true, true);
	setProps(HookedCall::IServerImpl__ReqAddItem, true, true);
	setProps(HookedCall::IServerImpl__ReqRemoveItem, true, true);
	setProps(HookedCall::IServerImpl__ReqModifyItem, true, true);
	setProps(HookedCall::IServerImpl__ReqSetCash, true, true);
	setProps(HookedCall::IServerImpl__ReqChangeCash, true, true);
	setProps(HookedCall::IServerImpl__BaseEnter, true, true);
	setProps(HookedCall::IServerImpl__BaseExit, true, true);
	setProps(HookedCall::IServerImpl__LocationEnter, true, true);
	setProps(HookedCall::IServerImpl__LocationExit, true, true);
	setProps(HookedCall::IServerImpl__BaseInfoRequest, true, true);
	setProps(HookedCall::IServerImpl__LocationInfoRequest, true, true);
	setProps(HookedCall::IServerImpl__GFObjSelect, true, true);
	setProps(HookedCall::IServerImpl__GFGoodVaporized, true, true);
	setProps(HookedCall::IServerImpl__MissionResponse, true, true);
	setProps(HookedCall::IServerImpl__TradeResponse, true, true);
	setProps(HookedCall::IServerImpl__GFGoodBuy, true, true);
	setProps(HookedCall::IServerImpl__GFGoodSell, true, true);
	setProps(HookedCall::IServerImpl__SystemSwitchOutComplete, true, true);
	setProps(HookedCall::IServerImpl__PlayerLaunch, true, true);
	setProps(HookedCall::IServerImpl__LaunchComplete, true, true);
	setProps(HookedCall::IServerImpl__JumpInComplete, true, true);
	setProps(HookedCall::IServerImpl__Hail, true, true);
	setProps(HookedCall::IServerImpl__SPObjUpdate, true, true);
	setProps(HookedCall::IServerImpl__SPMunitionCollision, true, true);
	setProps(HookedCall::IServerImpl__SPObjCollision, true, true);
	setProps(HookedCall::IServerImpl__SPRequestUseItem, true, true);
	setProps(HookedCall::IServerImpl__SPRequestInvincibility, true, true);
	setProps(HookedCall::IServerImpl__RequestEvent, true, true);
	setProps(HookedCall::IServerImpl__RequestCancel, true, true);
	setProps(HookedCall::IServerImpl__MineAsteroid, true, true);
	setProps(HookedCall::IServerImpl__RequestCreateShip, true, true);
	setProps(HookedCall::IServerImpl__SPScanCargo, true, true);
	setProps(HookedCall::IServerImpl__SetManeuver, true, true);
	setProps(HookedCall::IServerImpl__InterfaceItemUsed, true, true);
	setProps(HookedCall::IServerImpl__AbortMission, true, true);
	setProps(HookedCall::IServerImpl__SetWeaponGroup, true, true);
	setProps(HookedCall::IServerImpl__SetVisitedState, true, true);
	setProps(HookedCall::IServerImpl__RequestBestPath, true, true);
	setProps(HookedCall::IServerImpl__RequestPlayerStats, true, true);
	setProps(HookedCall::IServerImpl__PopupDialog, true, true);
	setProps(HookedCall::IServerImpl__RequestGroupPositions, true, true);
	setProps(HookedCall::IServerImpl__SetInterfaceState, true, true);
	setProps(HookedCall::IServerImpl__RequestRankLevel, true, true);
	setProps(HookedCall::IServerImpl__InitiateTrade, true, true);
	setProps(HookedCall::IServerImpl__TerminateTrade, true, true);
	setProps(HookedCall::IServerImpl__AcceptTrade, true, true);
	setProps(HookedCall::IServerImpl__SetTradeMoney, true, true);
	setProps(HookedCall::IServerImpl__AddTradeEquip, true, true);
	setProps(HookedCall::IServerImpl__DelTradeEquip, true, true);
	setProps(HookedCall::IServerImpl__RequestTrade, true, true);
	setProps(HookedCall::IServerImpl__StopTradeRequest, true, true);
	setProps(HookedCall::IServerImpl__SubmitChat, true, true);
}