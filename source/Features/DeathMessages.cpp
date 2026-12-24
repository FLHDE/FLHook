#include "Features/DeathMessages.hpp"

/**
 * @brief Converts a message about a death to what the game sends.
 * @param style The color and the size.
 * @param msg The message.
 * @return The converted message, or nothing if this is not possible.
 */
static std::vector<char> EncodeDeathMessage(const TextStyle& style, const std::wstring& msg)
{
	std::vector<char> encoded(0xFFFF);
	uint length = 0;
	if (Hk::Message::FMsgEncodeXML(style.Apply(msg), encoded.data(), encoded.size(), length).has_error())
		return {};

	encoded.resize(length);
	return encoded;
}

/**
 * @brief Sends a message about a death to everyone who wants to see it.
 * @param msg The message.
 * @param systemId The system where it happened.
 * @param clientVictim The player who died.
 * @param clientKiller The player who did it, or 0.
 */
static void SendDeathMessage(const std::wstring& msg, uint systemId, ClientId clientVictim, ClientId clientKiller)
{
	CallPluginsBefore(HookedCall::IEngine__SendDeathMessage, msg, systemId, clientVictim, clientKiller);

	const auto& styles = FLHookConfig::i()->messages.styles;
	const auto normal = EncodeDeathMessage(styles.deaths, msg);
	const auto normalSmall = EncodeDeathMessage({styles.deaths.color, MessageFormat::Small}, msg);
	const auto sameSystem = EncodeDeathMessage(styles.deathsInSystem, msg); // for players in the system where it happened
	const auto sameSystemSmall = EncodeDeathMessage({styles.deathsInSystem.color, MessageFormat::Small}, msg);
	if (normal.empty() || normalSmall.empty() || sameSystem.empty() || sameSystemSmall.empty())
		return;

	for (const ClientId client : Hk::Client::GetClients())
	{
		uint clientSystemId = 0;
		pub::Player::GetSystem(client, clientSystemId);
		const bool isInSystem = clientSystemId == systemId;

		// What the player chose with /set diemsg
		const DIEMSGTYPE wanted = ClientInfo[client].dieMsg;
		const bool isInvolved = client == clientVictim || client == clientKiller;
		if (wanted == DIEMSG_NONE || (wanted == DIEMSG_SYSTEM && !isInSystem) || (wanted == DIEMSG_SELF && !isInvolved))
			continue;

		const bool isSmall = ClientInfo[client].dieMsgSize == CS_SMALL;
		const auto& [usualSize, smallSize] = isInSystem || wanted == DIEMSG_SELF ? std::tie(sameSystem, sameSystemSmall) : std::tie(normal, normalSmall);
		const auto& encoded = isSmall ? smallSize : usualSize;
		Hk::Message::FMsgSendChat(client, encoded.data(), encoded.size());
	}
}

/**
 * @brief Describes with what a player was killed.
 * @param cause The cause.
 * @param unknown The text for all other causes.
 * @return The text for the message.
 */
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

void AnnounceDeath(ClientId client, DamageList dmg)
{
	if (!magic_enum::enum_integer(dmg.get_cause()))
		dmg = ClientInfo[client].dmgLast;

	const DamageCause cause = dmg.get_cause();
	const auto clientKiller = Hk::Client::GetClientIdByShip(dmg.get_inflictor_id());
	const std::wstring victimName = ToWChar(Players.GetActiveCharacterName(client));
	const auto& texts = FLHookConfig::i()->messages.deaths;

	std::wstring text;
	std::wstring eventType; // there is no event if this is empty
	if (clientKiller.has_value())
	{
		if (client == clientKiller.value() || cause == DamageCause::Suicide)
		{
			eventType = L"selfkill";
			text = ReplaceStr(texts.killedByOwnWeapon, L"%victim", victimName);
		}
		else if (cause == DamageCause::Admin)
		{
			eventType = L"admin";
			text = ReplaceStr(texts.killedByAdmin, L"%victim", victimName);
		}
		else
		{
			const std::wstring killerName = ToWChar(Players.GetActiveCharacterName(clientKiller.value()));
			eventType = L"player by=" + killerName;
			text = ReplaceStr(ReplaceStr(texts.killedByPlayer, L"%victim", victimName), L"%killer", killerName);
		}
		text = ReplaceStr(text, L"%type", GetKillType(cause, L"Somehow"));
	}
	else if (dmg.get_inflictor_id())
	{
		eventType = L"npc";
		text = ReplaceStr(ReplaceStr(texts.killedByNpc, L"%victim", victimName), L"%type", GetKillType(cause, L"Gun"));
	}
	else if (cause == DamageCause::Suicide)
	{
		eventType = L"suicide";
		text = ReplaceStr(texts.suicide, L"%victim", victimName);
	}
	else if (cause == DamageCause::Admin)
		text = ReplaceStr(texts.killedByAdmin, L"%victim", victimName);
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
