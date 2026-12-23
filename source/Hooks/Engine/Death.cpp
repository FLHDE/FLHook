#include "Hooks/Engine/Engine.hpp"

/**************************************************************************************************************
Send "Death: ..." chat-message
**************************************************************************************************************/

/// The message the way the game sends it, or nothing if it cannot be encoded.
static std::vector<char> EncodeDeathMessage(const std::wstring& style, const std::wstring& msg)
{
	std::vector<char> encoded(0xFFFF);
	uint length = 0;
	if (Hk::Message::FMsgEncodeXML(L"<TRA data=\"" + style + L"\" mask=\"-1\"/> <TEXT>" + XMLText(msg) + L"</TEXT>", encoded.data(), encoded.size(), length)
	        .has_error())
		return {};

	encoded.resize(length);
	return encoded;
}

static std::wstring SetSizeToSmall(const std::wstring& style)
{
	return style.substr(0, 8) + L"90";
}

void SendDeathMessage(const std::wstring& msg, uint systemId, ClientId clientVictim, ClientId clientKiller)
{
	CallPluginsBefore(HookedCall::IEngine__SendDeathMessage, msg, systemId, clientVictim, clientKiller);

	const auto& styles = FLHookConfig::i()->messages.msgStyle;
	const auto normal = EncodeDeathMessage(styles.deathMsgStyle, msg);
	const auto normalSmall = EncodeDeathMessage(SetSizeToSmall(styles.deathMsgStyle), msg);
	const auto sameSystem = EncodeDeathMessage(styles.deathMsgStyleSys, msg); // for players in the system where it happened
	const auto sameSystemSmall = EncodeDeathMessage(SetSizeToSmall(styles.deathMsgStyleSys), msg);
	if (normal.empty() || normalSmall.empty() || sameSystem.empty() || sameSystemSmall.empty())
		return;

	const auto& commands = FLHookConfig::i()->userCommands;
	PlayerData* playerData = nullptr;
	while ((playerData = Players.traverse_active(playerData)))
	{
		const auto client = playerData->iOnlineId;
		uint clientSystemId = 0;
		pub::Player::GetSystem(client, clientSystemId);
		const bool isInSystem = clientSystemId == systemId;

		// What the player chose with /set diemsg
		const DIEMSGTYPE wanted = commands.userCmdSetDieMsg ? ClientInfo[client].dieMsg : DIEMSG_ALL;
		const bool isInvolved = client == clientVictim || client == clientKiller;
		if (wanted == DIEMSG_NONE || (wanted == DIEMSG_SYSTEM && !isInSystem) || (wanted == DIEMSG_SELF && !isInvolved))
			continue;

		const bool isSmall = commands.userCmdSetDieMsgSize && ClientInfo[client].dieMsgSize == CS_SMALL;
		const auto& [usualSize, smallSize] = isInSystem || wanted == DIEMSG_SELF ? std::tie(sameSystem, sameSystemSmall) : std::tie(normal, normalSmall);
		const auto& encoded = isSmall ? smallSize : usualSize;
		Hk::Message::FMsgSendChat(client, encoded.data(), encoded.size());
	}
}

/**************************************************************************************************************
Called when ship was destroyed
**************************************************************************************************************/

/// What the player was killed with, for the text of the message
static std::wstring GetKillType(DamageCause cause, const std::wstring& unknown)
{
	switch (cause)
	{
		case DamageCause::Collision:
			return L"Collision";
		case DamageCause::Gun:
			return L"Gun";
		case DamageCause::MissileTorpedo:
			return L"Missile/Torpedo";
		case DamageCause::CruiseDisrupter:
		case DamageCause::DummyDisrupter:
		case DamageCause::UnkDisrupter:
			return L"Cruise Disruptor";
		case DamageCause::Mine:
			return L"Mine";
		case DamageCause::Suicide:
			return L"Suicide";
		default:
			return unknown;
	}
}

/// Tells the players, and the admin socket and the plugins with an event, who killed the player.
static void AnnounceDeath(ClientId client, DamageList dmg)
{
	if (!magic_enum::enum_integer(dmg.get_cause()))
		dmg = ClientInfo[client].dmgLast;

	const DamageCause cause = dmg.get_cause();
	const auto clientKiller = Hk::Client::GetClientIdByShip(dmg.get_inflictor_id());
	const std::wstring victimName = ToWChar(Players.GetActiveCharacterName(client));
	const auto& texts = FLHookConfig::i()->messages.msgStyle;

	std::wstring text;
	std::wstring eventType; // there is no event if this is empty
	if (clientKiller.has_value())
	{
		if (client == clientKiller.value() || cause == DamageCause::Suicide)
		{
			eventType = L"selfkill";
			text = ReplaceStr(texts.deathMsgTextSelfKill, L"%victim", victimName);
		}
		else if (cause == DamageCause::Admin)
		{
			eventType = L"admin";
			text = ReplaceStr(texts.deathMsgTextAdminKill, L"%victim", victimName);
		}
		else
		{
			const std::wstring killerName = ToWChar(Players.GetActiveCharacterName(clientKiller.value()));
			eventType = L"player by=" + killerName;
			text = ReplaceStr(ReplaceStr(texts.deathMsgTextPlayerKill, L"%victim", victimName), L"%killer", killerName);
		}
		text = ReplaceStr(text, L"%type", GetKillType(cause, L"Somehow"));
	}
	else if (dmg.get_inflictor_id())
	{
		eventType = L"npc";
		text = ReplaceStr(ReplaceStr(texts.deathMsgTextNPC, L"%victim", victimName), L"%type", GetKillType(cause, L"Gun"));
	}
	else if (cause == DamageCause::Suicide)
	{
		eventType = L"suicide";
		text = ReplaceStr(texts.deathMsgTextSuicide, L"%victim", victimName);
	}
	else if (cause == DamageCause::Admin)
		text = ReplaceStr(texts.deathMsgTextAdminKill, L"%victim", victimName);
	else
		text = L"Death: " + victimName + L" has died";

	if (FLHookConfig::i()->messages.dieMsg && !text.empty())
	{
		uint systemId = 0;
		pub::Player::GetSystem(client, systemId);
		SendDeathMessage(text, systemId, client, clientKiller.has_value() ? clientKiller.value() : 0);
	}

	if (!eventType.empty())
		ProcessEvent(L"kill victim=" + victimName + L" type=" + eventType);
}

namespace IEngineHook
{

	void __stdcall ShipDestroyed(DamageList* dmgList, DWORD* ecx, uint kill)
	{
		CallPluginsBefore(HookedCall::IEngine__ShipDestroyed, dmgList, ecx, kill);

		TRY_HOOK
		{
			if (kill == 1)
			{
				auto* cship = reinterpret_cast<CShip*>(ecx[4]);
				ClientId client = cship->GetOwnerPlayer();

				if (client)
				{ // a player was killed
					DamageList dmg;
					try
					{
						dmg = *dmgList;
					}
					catch (...)
					{
						return;
					}

					AnnounceDeath(client, dmg);
				}

				ClientInfo[client].shipOld = ClientInfo[client].ship;
				ClientInfo[client].ship = 0;
			}
		}
		CATCH_HOOK({})
	}

	FARPROC g_OldShipDestroyed;

	__declspec(naked) void Naked__ShipDestroyed()
	{
		__asm {
        mov eax, [esp+0Ch] ; +4
        mov edx, [esp+4]
        push ecx
        push edx
        push ecx
        push eax
        call ShipDestroyed
        pop ecx
        mov eax, [g_OldShipDestroyed]
        jmp eax
		}
	}

	/**************************************************************************************************************
	Called when base was destroyed
	**************************************************************************************************************/

	void BaseDestroyed(uint objectId, ClientId clientBy)
	{
		CallPluginsBefore(HookedCall::IEngine__BaseDestroyed, objectId, clientBy);

		uint baseId = 0;
		pub::SpaceObj::GetDockingTarget(objectId, baseId);
		const std::wstring baseName = baseId ? Hk::Client::GetBaseNickByID(baseId).value_or(L"") : L"";
		const auto* killer = ToWCharSafe(Players.GetActiveCharacterName(clientBy));
		ProcessEvent(std::format(L"basedestroy basename={} basehash={} solarhash={} by={}", baseName, objectId, baseId, killer));
	}

} // namespace IEngineHook
