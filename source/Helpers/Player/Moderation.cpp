#include "Helpers/Player/Player.hpp"

namespace Hk::Player
{
	cpp::result<void, Error> Kick(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		CAccount* account = Players.FindAccountFromClientID(client);
		account->ForceLogout();
		return {};
	}

	cpp::result<void, Error> KickReason(const std::variant<uint, std::wstring>& player, const std::wstring& reason)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		if (!reason.empty())
			MsgAndKick(client, reason, FLHookConfig::Get()->messages.kickDelay);
		else
			Players.FindAccountFromClientID(client)->ForceLogout();

		return {};
	}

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

	void DelayedKick(ClientId client, uint seconds)
	{
		mstime kickTime = Hk::Time::GetUnixMiliseconds() + (seconds * 1000ull);
		if (!ClientInfo[client].kickTime || ClientInfo[client].kickTime > kickTime)
			ClientInfo[client].kickTime = kickTime;
	}

	cpp::result<void, Error> Ban(const std::variant<uint, std::wstring>& player, bool ban)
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

	cpp::result<void, Error> TempBan(const std::variant<uint, std::wstring>& player, uint duration)
	{
		uint clientId = 0;
		if (player.index() != 0)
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

	cpp::result<void, Error> Kill(const std::variant<uint, std::wstring>& player)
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

	cpp::result<bool, Error> GetReservedSlot(const std::variant<uint, std::wstring>& player)
	{
		const auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error() || !account.value())
			return cpp::fail(Error::CharacterDoesNotExist);

		const std::string settingsFile = Hk::Client::GetSettingsFile(account.value());

		return IniGetB(settingsFile, "Settings", "ReservedSlot", false);
	}

	cpp::result<void, Error> SetReservedSlot(const std::variant<uint, std::wstring>& player, bool reservedSlot)
	{
		auto account = Hk::Client::ExtractAccount(player);
		if (account.has_error())
			return cpp::fail(Error::CharacterDoesNotExist);

		const std::string settingsFile = Hk::Client::GetSettingsFile(account.value());

		IniWrite(settingsFile, "Settings", "ReservedSlot", reservedSlot ? "yes" : "no");

		return {};
	}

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
