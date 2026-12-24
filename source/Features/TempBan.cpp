#include "Global.hpp"

void TempBanManager::ClearFinishedTempBans()
{
	auto timeNow = Hk::Time::GetUnixMiliseconds();
	auto it = tempBanList.begin();
	while (it != tempBanList.end())
	{
		if ((*it).banEnd < timeNow)
		{
			it = tempBanList.erase(it);
		}
		else
		{
			it++;
		}
	}
}

void TempBanManager::AddTempBan(ClientId client, uint durationInMin, const std::wstring& banReason)
{
	if (!FLHookConfig::i()->general.tempBansEnabled)
		return;

	auto account = Hk::Client::GetAccountByClientID(client);
	const auto accId = Hk::Client::GetAccountID(account);

	TempBanInfo banInfo;
	banInfo.banStart = Hk::Time::GetUnixMiliseconds();
	banInfo.banEnd = banInfo.banStart + static_cast<mstime>(durationInMin) * 60000;
	banInfo.accountId = accId.value();

	if (!banReason.empty())
	{
		Hk::Player::KickReason(client, banReason);
	}
	else
	{
		Hk::Player::Kick(client);
	}

	tempBanList.push_back(banInfo);
}

void TempBanManager::AddTempBan(ClientId client, uint durationInMin)
{
	AddTempBan(client, durationInMin, L"");
}

bool TempBanManager::CheckIfTempBanned(ClientId client)
{
	if (!FLHookConfig::i()->general.tempBansEnabled)
		return false;

	// There is no account if the server has refused the player
	const auto id = Hk::Client::GetAccountID(Players.FindAccountFromClientID(client));
	return id.has_value() && std::ranges::find(tempBanList, id.value(), &TempBanInfo::accountId) != tempBanList.end();
}
