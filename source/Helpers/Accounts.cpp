#include "Global.hpp"
#include <FLHook/Hooks/PatchList.hpp>
#include "Helpers/Helpers.hpp"

namespace Hk::Client
{
	/** @brief Finds the account of a character, who does not have to be online. */
	cpp::result<CAccount*, Error> GetAccountByCharName(const std::wstring& character)
	{
		st6::wstring gameString(ToUShort(character.c_str()));
		CAccount* account = Players.FindAccountFromCharacterName(gameString);

		if (!account)
			return cpp::fail(Error::CharacterDoesNotExist);

		return account;
	}

	/** @brief Finds the ID of an account. */
	cpp::result<const std::wstring, Error> GetAccountID(CAccount* account)
	{
		if (account && account->wszAccId)
			return account->wszAccId;

		return cpp::fail(Error::CannotGetAccount);
	}

	/** @brief Checks whether the file of a character is encrypted. */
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

	/** @brief Finds the folder of an account. */
	std::wstring GetAccountDirName(const CAccount* account)
	{
		if (!account || !account->wszAccId)
			return L"";

		static const auto GetFLName = reinterpret_cast<GetFLNameFunction>(SRV_ADDR(0x66370));

		char folder[1024] = "";
		GetFLName(folder, account->wszAccId);
		return ToWide(folder);
	}

	/** @brief Finds the folder with the files of an account. */
	std::string GetAccountFolder(const CAccount* account)
	{
		return CoreGlobals::GetConst()->accountsPath + ToNarrow(GetAccountDirName(account)) + "\\";
	}

	/** @brief Finds the file with what the players of an account have set with commands. */
	std::string GetSettingsFile(const CAccount* account)
	{
		return GetAccountFolder(account) + "flhookuser.ini";
	}

	/** @brief Finds how the file of a character is called, whether it exists or not. */
	std::wstring GetFileNameByCharName(const std::wstring& character)
	{
		static const auto GetFLName = reinterpret_cast<GetFLNameFunction>(SRV_ADDR(0x66370));

		char fileName[1024] = "";
		GetFLName(fileName, character.c_str());
		return ToWide(fileName);
	}

	/** @brief Finds the file of a character. */
	cpp::result<const std::wstring, Error> GetCharFileName(const PlayerRef& player)
	{
		const auto character = ExtractCharacterName(player);
		if (character.has_error())
			return cpp::fail(character.error());
		if (const auto account = GetAccountByCharName(character.value()); account.has_error())
			return cpp::fail(account.error());
		return GetFileNameByCharName(character.value());
	}

	/** @brief Finds the file of a character, whether it exists or not. */
	std::string GetCharFilePath(const CAccount* account, const std::wstring& character)
	{
		return GetAccountFolder(account) + ToNarrow(GetFileNameByCharName(character)) + ".fl";
	}

	/** @brief Stops anyone from logging in to an account. */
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

	/** @brief Allows to log in to an account again. */
	cpp::result<void, Error> UnlockAccountAccess(CAccount* account)
	{
		const auto accountId = GetAccountID(account);
		if (accountId.has_error())
			return cpp::fail(accountId.error());

		st6::wstring gameString(ToUShort(accountId.value().c_str()));
		Players.UnlockAccountAccess(gameString);
		return {};
	}

	/** @brief Kicks whoever is logged in to an account. */
	void KickFromAccount(CAccount* account)
	{
		LockAccountAccess(account, true);
		UnlockAccountAccess(account);
	}

	/** @brief Finds the name of a character. */
	cpp::result<std::wstring, Error> ExtractCharacterName(const PlayerRef& player)
	{
		if (const ClientId client = ExtractClientID(player); client != UINT_MAX)
		{
			const auto character = GetCharacterNameByID(client);
			if (character.has_error())
				return cpp::fail(character.error());
			return character.value();
		}

		if (const auto* character = std::get_if<std::wstring>(&player))
			return *character;
		return cpp::fail(Error::InvalidClientId);
	}

	/** @brief Finds the account of a character. */
	cpp::result<CAccount*, Error> ExtractAccount(const PlayerRef& player)
	{
		if (ClientId client = Hk::Client::ExtractClientID(player); client != UINT_MAX)
			return Players.FindAccountFromClientID(client);

		if (std::holds_alternative<uint>(player))
			return nullptr;

		const auto account = GetAccountByCharName(std::get<std::wstring>(player));
		if (account.has_error())
		{
			return cpp::fail(account.error());
		}

		return account.value();
	}

	/** @brief Finds the account of a player. */
	CAccount* GetAccountByClientID(ClientId client)
	{
		if (!Hk::Client::IsValidClientID(client))
			return nullptr;

		return Players.FindAccountFromClientID(client);
	}

	/** @brief Finds the account of a player. */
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
