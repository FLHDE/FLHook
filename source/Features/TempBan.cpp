#include "Global.hpp"

void TempBanManager::ClearFinishedTempBans()
{
	auto timeNow = Hk::Time::GetUnixMiliseconds();
	auto it = bans.begin();
	while (it != bans.end())
	{
		if ((*it).banEnd < timeNow)
		{
			it = bans.erase(it);
		}
		else
		{
			it++;
		}
	}
}

void TempBanManager::AddTempBan(ClientId client, uint durationInMinutes, const std::wstring& banReason)
{
	if (!FLHookConfig::Get()->general.tempBansEnabled)
		return;

	auto account = Hk::Client::GetAccountByClientID(client);
	const auto accountId = Hk::Client::GetAccountID(account);
	if (accountId.has_error())
	{
		Hk::Player::Kick(client); // there is nothing to ban, because the login is not finished yet
		return;
	}

	TempBanInfo banInfo;
	banInfo.banStart = Hk::Time::GetUnixMiliseconds();
	banInfo.banEnd = banInfo.banStart + static_cast<mstime>(durationInMinutes) * 60000;
	banInfo.accountId = accountId.value();

	if (!banReason.empty())
	{
		Hk::Player::KickReason(client, banReason);
	}
	else
	{
		Hk::Player::Kick(client);
	}

	bans.push_back(banInfo);
}

void TempBanManager::AddTempBan(ClientId client, uint durationInMinutes)
{
	AddTempBan(client, durationInMinutes, L"");
}

bool TempBanManager::CheckIfTempBanned(ClientId client)
{
	if (!FLHookConfig::Get()->general.tempBansEnabled)
		return false;

	// There is no account if the server has refused the player
	const auto id = Hk::Client::GetAccountID(Players.FindAccountFromClientID(client));
	return id.has_value() && std::ranges::find(bans, id.value(), &TempBanInfo::accountId) != bans.end();
}
