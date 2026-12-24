#include "Global.hpp"
#include "Helpers/Helpers.hpp"

namespace Hk::Client
{
	cpp::result<CAccount*, Error> GetAccountByCharName(const std::wstring& character)
	{
		st6::wstring flStr(ToUShort(character.c_str()));
		CAccount* acc = Players.FindAccountFromCharacterName(flStr);

		if (!acc)
			return cpp::fail(Error::CharacterDoesNotExist);

		return acc;
	}

	cpp::result<const std::wstring, Error> GetAccountID(CAccount* acc)
	{
		if (acc && acc->wszAccId)
			return acc->wszAccId;

		return cpp::fail(Error::CannotGetAccount);
	}

	bool IsEncoded(const std::string& scFilename)
	{
		bool bRet = false;
		FILE* f = nullptr;
		fopen_s(&f, scFilename.c_str(), "r");
		if (!f)
			return false;

		char szMagic[] = "FLS1";
		char szFile[sizeof(szMagic)] = "";
		fread(szFile, 1, sizeof(szMagic), f);
		if (!strncmp(szMagic, szFile, sizeof(szMagic) - 1))
			bRet = true;
		fclose(f);

		return bRet;
	}

	std::wstring GetAccountDirName(const CAccount* acc)
	{
		if (!acc || !acc->wszAccId)
			return L"";

		static const auto GetFLName = reinterpret_cast<_GetFLName>(SRV_ADDR(0x66370));

		char szDir[1024] = "";
		GetFLName(szDir, acc->wszAccId);
		return stows(szDir);
	}

	std::string GetAccountFolder(const CAccount* acc)
	{
		return CoreGlobals::c()->accPath + wstos(GetAccountDirName(acc)) + "\\";
	}

	std::string GetSettingsFile(const CAccount* acc)
	{
		return GetAccountFolder(acc) + "flhookuser.ini";
	}

	cpp::result<const std::wstring, Error> GetCharFileName(const std::variant<uint, std::wstring>& player, bool returnValueIfNoFile)
	{
		static const auto GetFLName = reinterpret_cast<_GetFLName>(SRV_ADDR(0x66370));

		std::string buffer(1024, '\0');

		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX)
		{
			if (const auto character = GetCharacterNameByID(client); character.has_error())
				return cpp::fail(character.error());

			GetFLName(buffer.data(), ToWChar(Players.GetActiveCharacterName(client)));
		}
		else if ((player.index() && GetAccountByCharName(std::get<std::wstring>(player))) || returnValueIfNoFile)
		{
			GetFLName(buffer.data(), std::get<std::wstring>(player).c_str());
		}
		else
		{
			return cpp::fail(Error::InvalidClientId);
		}

		buffer.resize(1024);
		return stows(buffer);
	}

	cpp::result<const std::wstring, Error> GetCharFileName(const std::variant<uint, std::wstring>& player)
	{
		return GetCharFileName(player, false);
	}

	/// The file of a character of this account, whether it exists or not.
	std::string GetCharFilePath(const CAccount* acc, const std::wstring& character)
	{
		return GetAccountFolder(acc) + wstos(GetCharFileName(character, true).value()) + ".fl";
	}

	cpp::result<void, Error> LockAccountAccess(CAccount* acc, bool bKick)
	{
		const std::array<char, 1> jmp = {'\xEB'};
		const std::array<char, 1> jbe = {'\x76'};

		const auto accountId = GetAccountID(acc);
		if (accountId.has_error())
			return cpp::fail(accountId.error());

		st6::wstring flStr(ToUShort(accountId.value().c_str()));

		auto* pJump = reinterpret_cast<void*>(0x06D52A6A);
		if (!bKick)
			WriteProcMem(pJump, jmp.data(), 1);

		Players.LockAccountAccess(flStr); // also kicks player on this account
		if (!bKick)
			WriteProcMem(pJump, jbe.data(), 1);

		return {};
	}

	cpp::result<void, Error> UnlockAccountAccess(CAccount* acc)
	{
		const auto accountId = GetAccountID(acc);
		if (accountId.has_error())
			return cpp::fail(accountId.error());

		st6::wstring flStr(ToUShort(accountId.value().c_str()));
		Players.UnlockAccountAccess(flStr);
		return {};
	}

	cpp::result<CAccount*, Error> ExtractAccount(const std::variant<uint, std::wstring>& player)
	{
		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX)
			return Players.FindAccountFromClientID(client);

		if (!player.index())
			return nullptr;

		const auto acc = GetAccountByCharName(std::get<std::wstring>(player));
		if (acc.has_error())
		{
			return cpp::fail(acc.error());
		}

		return acc.value();
	}

	CAccount* GetAccountByClientID(ClientId client)
	{
		if (!Hk::Client::IsValidClientID(client))
			return nullptr;

		return Players.FindAccountFromClientID(client);
	}

	std::wstring GetAccountIdByClientID(ClientId client)
	{
		if (Hk::Client::IsValidClientID(client))
		{
			CAccount const* acc = GetAccountByClientID(client);
			if (acc && acc->wszAccId)
			{
				return acc->wszAccId;
			}
		}
		return L"";
	}
} // namespace Hk::Client
