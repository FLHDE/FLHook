#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	/** @brief Kicks a player at once. */
	cpp::result<void, Error> Kick(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		CAccount* account = Players.FindAccountFromClientID(client);
		account->ForceLogout();
		return {};
	}

	/** @brief Kicks a player after telling them why. */
	cpp::result<void, Error> KickReason(const PlayerRef& player, const std::wstring& reason)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		if (!reason.empty())
			MsgAndKick(client, reason, FLHookConfig::Get()->messages.kickDelay);
		else
			Players.FindAccountFromClientID(client)->ForceLogout();

		return {};
	}

	/** @brief Tells a player the reason, and kicks them later. */
	cpp::result<void, Error> MsgAndKick(ClientId client, const std::wstring& reason, uint interval)
	{
		if (!ClientInfo[client].kickTime)
		{
			const auto& messages = FLHookConfig::Get()->messages;
			Hk::Message::FMsg(client, messages.styles.kick.Apply(ReplaceStr(messages.kickMessage, L"%reason", reason)));
			ClientInfo[client].kickTime = Hk::Time::GetUnixMiliseconds() + interval;
		}

		return {};
	}

	/** @brief Kicks a player later. */
	void DelayedKick(ClientId client, uint seconds)
	{
		mstime kickTime = Hk::Time::GetUnixMiliseconds() + (seconds * 1000ULL);
		if (!ClientInfo[client].kickTime || ClientInfo[client].kickTime > kickTime)
			ClientInfo[client].kickTime = kickTime;
	}

	/** @brief Bans an account, or lifts the ban. */
	cpp::result<void, Error> Ban(const PlayerRef& player, bool ban)
	{
		auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error())
			return cpp::fail(Error::CharacterDoesNotExist);

		auto id = Client::GetAccountID(account.value());
		if (id.has_error())
			return cpp::fail(id.error());

		st6::wstring gameString(ToUShort(id.value().c_str()));
		Players.BanAccount(gameString, ban);
		return {};
	}

	/** @brief Bans a player for some time. */
	cpp::result<void, Error> TempBan(const PlayerRef& player, uint duration)
	{
		uint clientId = 0;
		if (std::holds_alternative<std::wstring>(player))
		{
			const auto& characterName = std::get<std::wstring>(player);
			auto client = Hk::Client::GetClientIdFromCharName(characterName);
			if (client.has_error())
			{
				return cpp::fail(client.error());
			}
			clientId = client.value();
		}
		else
		{
			clientId = std::get<uint>(player);
		}

		if (!Hk::Client::IsValidClientID(clientId))
			return cpp::fail(Error::InvalidClientId);

		TempBanManager::Get()->AddTempBan(clientId, duration);

		return {};
	}

	/** @brief Destroys the ship of a player. */
	cpp::result<void, Error> Kill(const PlayerRef& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		uint ship = 0;
		pub::Player::GetShip(client, ship);
		if (!ship)
			return cpp::fail(Error::PlayerNotInSpace);

		pub::SpaceObj::SetRelativeHealth(ship, 0.0f);

		return {};
	}

	/** @brief Finds whether a player can join when the server is almost full. */
	cpp::result<bool, Error> GetReservedSlot(const PlayerRef& player)
	{
		const auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error() || !account.value())
			return cpp::fail(Error::CharacterDoesNotExist);

		const std::string settingsFile = Hk::Client::GetSettingsFile(account.value());

		return IniGetB(settingsFile, "Settings", "ReservedSlot", false);
	}

	/** @brief Decides whether a player can join when the server is almost full. */
	cpp::result<void, Error> SetReservedSlot(const PlayerRef& player, bool reservedSlot)
	{
		auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error())
			return cpp::fail(Error::CharacterDoesNotExist);

		const std::string settingsFile = Hk::Client::GetSettingsFile(account.value());

		IniWrite(settingsFile, "Settings", "ReservedSlot", reservedSlot ? "yes" : "no");

		return {};
	}

	/** @brief Makes the checks for cheaters that the server makes when a player leaves a base, and kicks the player if they fail. */
	cpp::result<void, Error> AntiCheat(ClientId client)
	{
		if (Hk::Player::GetShip(client).has_value())
			return {};

		// These are the checks that the server makes when a player leaves a base
		const PlayerData* data = &Players[client];
		const bool isCheating = CallMember<bool>(SRV_ADDR(0x70120), data) || CallMember<bool>(SRV_ADDR(0x6FD20), data) ||
		    CallMember<int>(SRV_ADDR(0x6FAF0), data) > data->iWorth || CallMember<bool>(SRV_ADDR(0x6FAA0), data);
		if (!isCheating)
			return {};

		Kick(client);
		return cpp::fail(Error::UnknownError);
	}
} // namespace Hk::Player
