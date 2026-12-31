#include "Features/DeathMessages.hpp"

/**
 * @brief Converts a message about a death to what the game sends.
 * @param style The color and the size.
 * @param message The message.
 * @return The converted message, or nothing if this is not possible.
 */
static std::vector<char> EncodeDeathMessage(const TextStyle& style, const std::wstring& message)
{
	std::vector<char> encoded(0xFFFF);
	uint length = 0;
	if (Hk::Message::FMsgEncodeXML(style.Apply(message), encoded.data(), encoded.size(), length).has_error())
		return {};

	encoded.resize(length);
	return encoded;
}

/**
 * @brief Tells the plugins about a death, and sends a message about it to everyone who wants to see it.
 * @param message The message. If it is empty, only the plugins are told.
 * @param systemId The system where it happened.
 * @param clientVictim The player who died.
 * @param clientKiller The player who did it, or 0.
 */
static void SendDeathMessage(const std::wstring& message, uint systemId, ClientId clientVictim, ClientId clientKiller)
{
	// Plugins use this for more than the message, for example to pay a bounty
	CallPluginsBefore(HookedCall::IEngine__SendDeathMessage, message, systemId, clientVictim, clientKiller);

	const auto& messages = FLHookConfig::Get()->messages;
	if (!messages.dieMsg || message.empty())
		return;

	const auto& styles = messages.styles;
	const auto normal = EncodeDeathMessage(styles.deaths, message);
	const auto normalSmall = EncodeDeathMessage({styles.deaths.color, MessageFormat::Small}, message);
	const auto sameSystem = EncodeDeathMessage(styles.deathsInSystem, message); // for players in the system where it happened
	const auto sameSystemSmall = EncodeDeathMessage({styles.deathsInSystem.color, MessageFormat::Small}, message);
	if (normal.empty() || normalSmall.empty() || sameSystem.empty() || sameSystemSmall.empty())
		return;

	for (const ClientId client : Hk::Client::GetClients())
	{
		uint clientSystemId = 0;
		pub::Player::GetSystem(client, clientSystemId);
		const bool isInSystem = clientSystemId == systemId;

		// What the player chose with /set diemsg
		const ShownDeathMessages wanted = ClientInfo[client].deathMessages;
		const bool isInvolved = client == clientVictim || client == clientKiller;
		if (wanted == ShownDeathMessages::None || (wanted == ShownDeathMessages::System && !isInSystem) || (wanted == ShownDeathMessages::Self && !isInvolved))
			continue;

		const bool isSmall = ClientInfo[client].deathMessageSize == ChatSize::Small;
		const auto& [usualSize, smallSize] =
		    isInSystem || wanted == ShownDeathMessages::Self ? std::tie(sameSystem, sameSystemSmall) : std::tie(normal, normalSmall);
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

/** @brief Tells the players, and the admin socket with an event, who has killed a player. */
void AnnounceDeath(ClientId client, DamageList damage)
{
	if (!magic_enum::enum_integer(damage.get_cause()))
		damage = ClientInfo[client].lastDamage;

	const DamageCause cause = damage.get_cause();
	const auto clientKiller = Hk::Client::GetClientIdByShip(damage.get_inflictor_id());
	const std::wstring victimName = ToWChar(Players.GetActiveCharacterName(client));
	const auto& texts = FLHookConfig::Get()->messages.deaths;

	std::wstring text;
	std::wstring eventType;
	if (cause == DamageCause::Admin)
	{
		eventType = L"admin";
		text = ReplaceStr(texts.killedByAdmin, L"%victim", victimName);
	}
	else if (clientKiller.has_value())
	{
		if (client == clientKiller.value() || cause == DamageCause::Suicide)
		{
			eventType = L"selfkill";
			text = ReplaceStr(texts.killedByOwnWeapon, L"%victim", victimName);
		}
		else
		{
			const std::wstring killerName = ToWChar(Players.GetActiveCharacterName(clientKiller.value()));
			eventType = L"player by=" + killerName;
			text = ReplaceStr(ReplaceStr(texts.killedByPlayer, L"%victim", victimName), L"%killer", killerName);
		}
		text = ReplaceStr(text, L"%type", GetKillType(cause, L"Somehow"));
	}
	else if (damage.get_inflictor_id())
	{
		eventType = L"npc";
		text = ReplaceStr(ReplaceStr(texts.killedByNpc, L"%victim", victimName), L"%type", GetKillType(cause, L"Gun"));
	}
	else if (cause == DamageCause::Suicide)
	{
		eventType = L"suicide";
		text = ReplaceStr(texts.suicide, L"%victim", victimName);
	}
	else
	{
		eventType = L"unknown";
		text = ReplaceStr(texts.other, L"%victim", victimName);
	}

	uint systemId = 0;
	pub::Player::GetSystem(client, systemId);
	SendDeathMessage(text, systemId, client, clientKiller.has_value() ? clientKiller.value() : 0);

	ProcessEvent(L"kill victim=" + victimName + L" type=" + eventType);
}
