#include "Helpers/Player/Player.hpp"
#include "Features/TempBan.hpp"

namespace Hk::Player
{
	using _FLAntiCheat = void(__stdcall*)();
	using _FLPossibleCheatingDetected = void(__stdcall*)(int iReason);
	constexpr auto AddrAntiCheat1 = 0x70120;
	constexpr auto AddrAntiCheat2 = 0x6FD20;
	constexpr auto AddrAntiCheat3 = 0x6FAF0;
	constexpr auto AddrAntiCheat4 = 0x6FAA0;
	constexpr auto PossibleCheatingDetectedAddr = 0x6F570;

	cpp::result<void, Error> Kick(const std::variant<uint, std::wstring>& player)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		CAccount* acc = Players.FindAccountFromClientID(client);
		acc->ForceLogout();
		return {};
	}

	cpp::result<void, Error> KickReason(const std::variant<uint, std::wstring>& player, const std::wstring& wscReason)
	{
		ClientId client = Hk::Client::ExtractClientID(player);
		RETURN_IF_OFFLINE(client);

		if (!wscReason.empty())
			MsgAndKick(client, wscReason, FLHookConfig::i()->messages.msgStyle.kickMsgPeriod);
		else
			Players.FindAccountFromClientID(client)->ForceLogout();

		return {};
	}

	cpp::result<void, Error> MsgAndKick(ClientId client, const std::wstring& wscReason, uint iIntervall)
	{
		if (!ClientInfo[client].tmKickTime)
		{
			std::wstring wscMsg = ReplaceStr(FLHookConfig::i()->messages.msgStyle.kickMsg, L"%reason", XMLText(wscReason));
			Hk::Message::FMsg(client, wscMsg);
			ClientInfo[client].tmKickTime = Hk::Time::GetUnixMiliseconds() + iIntervall;
		}

		return {};
	}

	void DelayedKick(ClientId client, uint secs)
	{
		mstime kick_time = Hk::Time::GetUnixMiliseconds() + (secs * 1000ull);
		if (!ClientInfo[client].tmKickTime || ClientInfo[client].tmKickTime > kick_time)
			ClientInfo[client].tmKickTime = kick_time;
	}

	cpp::result<void, Error> Ban(const std::variant<uint, std::wstring>& player, bool bBan)
	{
		auto acc = Hk::Client::ExtractAccount(player);
		if (acc.has_error())
			return cpp::fail(Error::CharacterDoesNotExist);

		auto id = Client::GetAccountID(acc.value());
		if (id.has_error())
			return cpp::fail(id.error());

		st6::wstring flStr((ushort*)id.value().c_str());
		Players.BanAccount(flStr, bBan);
		return {};
	}

	cpp::result<void, Error> TempBan(const std::variant<uint, std::wstring>& player, uint duration)
	{
		uint clientId = 0;
		if (player.index() != 0)
		{
			const auto& charName = std::get<std::wstring>(player);
			auto client = Hk::Client::GetClientIdFromCharName(charName);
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

		TempBanManager::i()->AddTempBan(clientId, duration);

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
		ClientId client = Hk::Client::ExtractClientID(player);

		const CAccount* acc = nullptr;
		if (client != UINT_MAX)
			acc = Players.FindAccountFromClientID(client);
		else
			acc = player.index() ? Hk::Client::GetAccountByCharName(std::get<std::wstring>(player)).value() : nullptr;

		if (!acc)
			return cpp::fail(Error::CharacterDoesNotExist);

		const auto dir = Hk::Client::GetAccountDirName(acc);
		std::string scUserFile = CoreGlobals::c()->accPath + wstos(dir) + "\\flhookuser.ini";

		return IniGetB(scUserFile, "Settings", "ReservedSlot", false);
	}

	cpp::result<void, Error> SetReservedSlot(const std::variant<uint, std::wstring>& player, bool bReservedSlot)
	{
		auto acc = Hk::Client::ExtractAccount(player);
		if (acc.has_error())
			return cpp::fail(Error::CharacterDoesNotExist);

		const auto dir = Hk::Client::GetAccountDirName(acc.value());
		std::string scUserFile = CoreGlobals::c()->accPath + wstos(dir) + "\\flhookuser.ini";

		if (bReservedSlot)
			IniWrite(scUserFile, "Settings", "ReservedSlot", "yes");
		else
			IniWrite(scUserFile, "Settings", "ReservedSlot", "no");

		return {};
	}

	// Anti cheat checking code by mc_horst. Will always return okay if the user is in space.
	cpp::result<void, Error> AntiCheat(ClientId client)
	{
		const auto AntiCheat1 = (_FLAntiCheat)((char*)hModServer + AddrAntiCheat1);
		const auto AntiCheat2 = (_FLAntiCheat)((char*)hModServer + AddrAntiCheat2);
		const auto AntiCheat3 = (_FLAntiCheat)((char*)hModServer + AddrAntiCheat3);
		const auto AntiCheat4 = (_FLAntiCheat)((char*)hModServer + AddrAntiCheat4);

		// Hack to make the linter happy
		(void)AntiCheat1;
		(void)AntiCheat2;
		(void)AntiCheat3;
		(void)AntiCheat4;

		// Check if ship in space
		if (const auto ship = Hk::Player::GetShip(client); ship.has_value())
		{
			return {};
		}

		char* szObjPtr = nullptr;
		memcpy(&szObjPtr, &Players, 4);
		szObjPtr += 0x418 * (client - 1);

		char cRes = 0;

		__asm {
			mov ecx, [szObjPtr]
			call [AntiCheat1]
			mov [cRes], al
		}

		if (cRes != 0)
		{ // kick
			Kick(client);
			return cpp::fail(Error::UnknownError);
		}

		__asm {
			mov ecx, [szObjPtr]
			call [AntiCheat2]
			mov [cRes], al
		}

		if (cRes != 0)
		{
			Kick(client);
			return cpp::fail(Error::UnknownError);
		}

		ulong lRet = 0;
		ulong lCompare = 0;
		__asm {
			mov ecx, [szObjPtr]
			mov eax, [ecx+0x320]
			mov [lCompare], eax
			call [AntiCheat3]
			mov [lRet], eax
		}

		if (lRet > lCompare)
		{
			Kick(client);
			return cpp::fail(Error::UnknownError);
		}

		__asm {
			mov ecx, [szObjPtr]
			call [AntiCheat4]
			mov [cRes], al
		}

		if (cRes != 0)
		{
			Kick(client);
			return cpp::fail(Error::UnknownError);
		}

		return {};
	}
} // namespace Hk::Player
