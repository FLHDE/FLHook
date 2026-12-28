#include "Global.hpp"
#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Helpers.hpp"

namespace Hk::Client
{
	cpp::result<CAccount*, Error> GetAccountByCharName(const std::wstring& character)
	{
		st6::wstring gameString(ToUShort(character.c_str()));
		CAccount* account = Players.FindAccountFromCharacterName(gameString);

		if (!account)
			return cpp::fail(Error::CharacterDoesNotExist);

		return account;
	}

	cpp::result<const std::wstring, Error> GetAccountID(CAccount* account)
	{
		if (account && account->wszAccId)
			return account->wszAccId;

		return cpp::fail(Error::CannotGetAccount);
	}

	bool IsEncoded(const std::string& fileName)
	{
		bool isEncoded = false;
		FILE* file = nullptr;
		fopen_s(&file, fileName.c_str(), "r");
		if (!file)
			return false;

		char magic[] = "FLS1";
		char start[sizeof(magic)] = "";
		fread(start, 1, sizeof(magic), file);
		if (!strncmp(magic, start, sizeof(magic) - 1))
			isEncoded = true;
		fclose(file);

		return isEncoded;
	}

	std::wstring GetAccountDirName(const CAccount* account)
	{
		if (!account || !account->wszAccId)
			return L"";

		static const auto GetFLName = reinterpret_cast<GetFLNameFunction>(SRV_ADDR(0x66370));

		char folder[1024] = "";
		GetFLName(folder, account->wszAccId);
		return ToWide(folder);
	}

	std::string GetAccountFolder(const CAccount* account)
	{
		return CoreGlobals::GetConst()->accountsPath + ToNarrow(GetAccountDirName(account)) + "\\";
	}

	std::string GetSettingsFile(const CAccount* account)
	{
		return GetAccountFolder(account) + "flhookuser.ini";
	}

	cpp::result<const std::wstring, Error> GetCharFileName(const std::variant<uint, std::wstring>& player, bool returnValueIfNoFile)
	{
		static const auto GetFLName = reinterpret_cast<GetFLNameFunction>(SRV_ADDR(0x66370));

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
		return ToWide(buffer);
	}

	cpp::result<const std::wstring, Error> GetCharFileName(const std::variant<uint, std::wstring>& player)
	{
		return GetCharFileName(player, false);
	}

	std::string GetCharFilePath(const CAccount* account, const std::wstring& character)
	{
		return GetAccountFolder(account) + ToNarrow(GetCharFileName(character, true).value()) + ".fl";
	}

	cpp::result<void, Error> LockAccountAccess(CAccount* account, bool kick)
	{
		const auto accountId = GetAccountID(account);
		if (accountId.has_error())
			return cpp::fail(accountId.error());

		st6::wstring gameString(ToUShort(accountId.value().c_str()));

		// The server also kicks the player, except if this is changed
		PatchList doNotKick;
		if (!kick)
			doNotKick.Write(SRV_ADDR(0x72A6A), {0xEB});
		Players.LockAccountAccess(gameString);
		return {};
	}

	cpp::result<void, Error> UnlockAccountAccess(CAccount* account)
	{
		const auto accountId = GetAccountID(account);
		if (accountId.has_error())
			return cpp::fail(accountId.error());

		st6::wstring gameString(ToUShort(accountId.value().c_str()));
		Players.UnlockAccountAccess(gameString);
		return {};
	}

	cpp::result<CAccount*, Error> ExtractAccount(const std::variant<uint, std::wstring>& player)
	{
		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX)
			return Players.FindAccountFromClientID(client);

		if (!player.index())
			return nullptr;

		const auto account = GetAccountByCharName(std::get<std::wstring>(player));
		if (account.has_error())
		{
			return cpp::fail(account.error());
		}

		return account.value();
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
			CAccount const* account = GetAccountByClientID(client);
			if (account && account->wszAccId)
			{
				return account->wszAccId;
			}
		}
		return L"";
	}
} // namespace Hk::Client
